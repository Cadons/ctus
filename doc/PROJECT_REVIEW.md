# ctus: revisione del progetto (bug, vulnerabilità, design)

Data: 2026-12-06. Commit analizzato: `2604b20` (main).

Ambito: libreria `lib/ctus` (circa 1.300 righe C++ escluse le intestazioni), test, build CMake/vcpkg, CI GitHub Actions, issue e Discussions GitHub aperte.

Metodo: lettura completa del codice. I bug più gravi sono stati riprodotti compilando la libreria con AddressSanitizer e UBSan e usando un server tus minimale in locale. I punti riprodotti sono marcati con **[verificato]**.

---

## 1. Sintesi

ctus implementa il core del protocollo tus 1.0 (creation, HEAD/PATCH, termination) e passa i test d'integrazione contro `tusd` nel caso semplice. Fuori dal percorso "upload completo in un'unica esecuzione" però ci sono problemi seri:

| Area | Stato | Note principali |
|---|---|---|
| Sicurezza | 🔴 Critico | Verifica TLS **disattivata** per ogni URL `https://`. File temporanei leggibili da tutti e mai cancellati |
| Correttezza protocollo | 🔴 | Codice di stato letto dalla stringa `HTTP/1.1` (issue #65). Offset `int`, quindi file > 2 GB non supportati (discussion #66). `Upload-Metadata` non in Base64 |
| Ripresa (resume) | 🔴 | Il ripristino dalla cache tra due esecuzioni non funziona: la cache non viene mai letta e salva `tusId` vuoto |
| Pause / cancel | 🟠 | `cancel()` non invia mai la `DELETE`. `pause()` non interrompe la richiesta in corso. Data race |
| HttpClient | 🟠 | La coda resta in uno stato incoerente se un callback lancia un'eccezione. Memory leak per ogni richiesta |
| Memoria / performance | 🟠 | L'intero file viene copiato su disco **e** in RAM. Il vettore dei chunk viene copiato a ogni PATCH (O(n²)) |
| API / design | 🟡 | Nessuna dependency injection, quindi niente unit test. Contratto d'errore misto (bool / eccezioni). glog nell'header pubblico. `LOG(FATAL)` termina l'host |
| Build / CI | 🟡 | `CTUS_SHARED` è PRIVATE (dllimport rotto su Windows). gtest e libzippp sono dipendenze di runtime. La CI non gira sui push a `main` |

---

## 2. Issue e Discussions aperte su GitHub

| # | Tipo | Titolo | Valutazione |
|---|---|---|---|
| #65 | Issue | Handle HTTP/2 response status codes correctly | **Confermata.** `HttpClient::getHttpReturnCode` (`HttpClient.cpp:60-69`) cerca `"HTTP/1.1 "` e restituisce `-1` altrimenti. `-1 < 400` fa finire *qualsiasi* risposta HTTP/2 (anche 500) nel callback di successo. `TusClient::uploadChunk` (`TusClient.cpp:266`) cerca il letterale `"204 No Content"`. Il ramo `409 Conflict` nel callback di successo è **codice morto**: 409 è ≥ 400 e va al callback d'errore **[verificato]**. Vedi §3.2 per una trappola nel fix |
| #66 | Discussion | Potential upload offset type bug | **Confermata, e il problema è più ampio.** `m_uploadOffset` è `int` (`TusClient.h:110`). Inoltre `std::stoi` viene usato anche per `Upload-Length` (`TusClient.cpp:220, 325-326`), `chunkSize` è `int` nel costruttore e in `FileChunker`, `TUSFile::m_resumeFrom`/`m_chunkNumber` sono `int`, e `ChunkUtility::getChunkSizeFromGB` va in overflow `int` per valori ≥ 3 (`ChunkUtility.cpp:13`). Serve un passaggio sistematico a `std::uint64_t`/`std::int64_t` e `std::stoull`. Nessuna risposta del maintainer |
| #64 | Discussion (Q&A) | Ctus HTTP Version question | Risolta concettualmente (risposta accettata: usare `CURLINFO_RESPONSE_CODE`). Il fix è tracciato in #65 |
| #11 | Issue | Implement support to TUS extensions | Aperta dal 2024. Mancano checksum, expiration e concatenation. `Md5Verifier` esiste già ma **non viene mai usato** nell'upload. Prima delle estensioni conviene risolvere §3 e §4 |
| #8, #19 | Announcements | Welcome / Core protocol | #8 rimanda ancora al vecchio repo `libtusclient` (anche il README e `vcpkg.json` lo fanno) |

---

## 3. Bug

### 3.1 Critici / alti

1. **La ripresa da cache tra due esecuzioni non funziona** **[verificato]**
   - `TusClient::initialize` crea `CacheRepository` con `make_unique` (`TusClient.cpp:32`). Il costruttore **non chiama `open()`** (lo fa solo la factory `create()`), quindi `findByHash` restituisce sempre `nullptr`.
   - `m_tusFile->setTusIdentifier()` non viene mai chiamato dopo la POST, e `CacheRepository::add` salva una *copia* fatta al momento dell'add (`CacheRepository.cpp:43`). Il file salvato contiene quindi `"tusId":"", "uploadOffset":0` anche dopo una pausa al 25 %.
   - Il costruttore di copia `TUSFile(const shared_ptr<TUSFile>&)` (`TUSFile.cpp:26-32`) non copia `m_resumeFrom` né `m_chunkNumber`.
   - Anche se il record venisse letto, `m_tusLocation` non viene mai valorizzato dalla cache e `upload()` fa sempre una nuova POST.
   - Il distruttore di `CacheRepository` salva la sua vista (vuota o parziale) e **sovrascrive** i record degli altri upload della stessa app.

2. **`cancel()` non invia mai la DELETE** **[verificato]**
   `cancel()` chiama `abortAll()` (`TusClient.cpp:312`), che imposta `m_abort = true`. La `execute()` successiva vede il flag, scarta la DELETE appena accodata e azzera il flag (`HttpClient.cpp:207-216`). Lo stesso effetto collaterale colpisce qualsiasi `execute()` dopo un `pause()` eseguito mentre non c'era nessuna richiesta in volo: per esempio la HEAD di `resume()` viene scartata in silenzio.

3. **Coda HTTP corrotta quando un callback lancia un'eccezione** **[verificato]**
   I callback d'errore di `TusClient` lanciano `TUSException`, e vengono invocati dentro `execute()` *prima* di `curl_easy_cleanup` e `pop()` (`HttpClient.cpp:250-264`). Di conseguenza la richiesta fallita resta in testa alla coda e viene **rieseguita** alla `execute()` successiva, mentre la nuova richiesta non parte. Il caso è stato riprodotto: callback d'errore chiamato 2 volte, richiesta successiva mai eseguita.

4. **Il costruttore con `chunkSize` esplicito è inutilizzabile** **[verificato]**
   Se `chunkSize > 0`, `FileChunker` non calcola `m_chunkNumber`, che resta 0 (`FileChunker.cpp:47-49`). `chunkFile()` non scrive niente, `loadChunks()` carica 0 chunk e `getChunks()` lancia `std::runtime_error("Chunks are empty")`. È una `runtime_error`, non una `TUSException`, quindi **esce da `upload()`** non gestita.

5. **File > 2 GB** (discussion #66): overflow di `int` e `std::stoi` che lancia `out_of_range`. L'eccezione viene catturata e loggata in `handleSuccessfulUpload`, l'offset non avanza, il loop continua finché `getChunks().at(i)` lancia `std::out_of_range`.

6. **Codici di stato e HTTP/2** (issue #65), vedi §2.

### 3.2 Medi

7. **Chunk indicizzato per numero, non per offset.** `uploadChunks` incrementa l'indice `i` a prescindere dall'`Upload-Offset` restituito dal server (`TusClient.cpp:198-208`). Dopo un conflitto (con il futuro fix di #65), oppure dopo un'interruzione di rete a metà PATCH (tusd conserva i byte parziali), il client invia il chunk `i` all'offset `X` del server: **corruzione silenziosa del file caricato**. Il fix di #65 *deve* leggere i dati dal file all'offset dichiarato dal server.
8. **Deadlock latente nel ramo 409.** `handleUploadConflict` chiama `getUploadInfo()`, quindi `execute()`, che prende di nuovo `m_queueMutex` mentre il chiamante (dentro `execute()`) lo tiene già: è un `std::mutex` non ricorsivo, quindi deadlock/UB. Oggi è irraggiungibile solo perché il ramo è morto (punto 6). Correggendo #65 senza ristrutturare il codice, il bug si attiva.
9. **`pause()`/`cancel()` non interrompono la richiesta in corso.** `curl_easy_perform` gira **con il mutex preso** (`HttpClient.cpp:236-265`), quindi `abortAll()` da un altro thread si blocca fino alla fine del trasferimento. Inoltre `progressCallback` restituisce sempre 0 e non c'è un meccanismo di abort. Con chunk da 10 MB su una connessione lenta la pausa può richiedere minuti.
10. **Data race.** `m_uploadOffset`, `m_uploadLength`, `m_tusLocation`, `m_uploadedChunks` e `HttpClient::m_abort` sono letti e scritti da più thread (scenario documentato nei test: upload in un thread, pause/cancel in un altro) senza sincronizzazione. Anche `sendRequest` fa `push` sulla coda senza lock (`HttpClient.cpp:132`).
11. **`m_retry` non inizializzato** (`TusClient.h:122`): UB alla prima lettura in `handleUploadConflict`.
12. **Location non risolta correttamente.** Della `Location` si tiene solo l'ultimo segmento, poi viene concatenato a `m_url` (`TusClient.cpp:150-154, 289`). Server che restituiscono URL su path o host diversi (CDN, reverse proxy, query string) si rompono. Se `Location` manca, l'errore viene solo stampato su `cerr` e il client continua facendo HEAD/PATCH sull'endpoint di creazione. Serve una risoluzione RFC 3986 relativa all'URL della richiesta (`CURLU`).
13. **Contatore `100 Continue`.** Con `Expect: 100-continue` (curl lo invia per body grandi), il primo `HTTP/1.1` trovato è `100`, quindi gli errori successivi vengono classificati come successo. Si risolve insieme a #65.
14. **`sanitizeUrl()` su stringa vuota**: `m_url.back()` è UB (`TusClient.cpp:456`). `setupCURLRequest` fa lo stesso con `request.getUrl().back()`.
15. **I chunk temporanei non vengono mai cancellati** **[verificato]**. `FileChunker` scrive in `temp/TUS/<app>/files/<uuid>` (`FileChunker.cpp:45`), mentre `CacheRepository::remove` cancella `temp/<app>/files/<uuid>` (`CacheRepository.cpp:51-52`): il path non coincide, e `removeChunkFiles()` è chiamato solo dai test. Ogni upload lascia **una copia completa del file** in `/tmp`.
16. **`upload()` ignora gli errori della POST/HEAD.** Se la POST fallisce viene lanciata un'eccezione da dentro `execute()` (con la coda incoerente del punto 3). Se la POST ha successo senza `Location`, il flusso prosegue comunque.
17. **Contratto d'errore incoerente.** `upload()`/`resume()`/`retry()` restituiscono `bool` ma possono lanciare `TUSException`, `std::runtime_error`, `std::filesystem::filesystem_error` o `std::out_of_range`, a seconda del punto in cui avviene l'errore.

### 3.3 Minori

- Memory leak di `curl_slist` a ogni richiesta (`setupCURLRequest` non chiama mai `curl_slist_free_all`) **[verificato con LSan]**.
- `CURLOPT_XFERINFODATA` punta a una variabile locale (`Progress progress{}` in `setupCURLRequest`): puntatore pendente, oggi innocuo solo perché il callback lo ignora.
- `m_buffer` è unico per client e `CURLOPT_POSTFIELDS` non copia i dati: con due richieste con body in coda, la prima punta a memoria liberata. Va usato `CURLOPT_COPYPOSTFIELDS` o un buffer per singolo `RequestTask`.
- Nessun `CURLOPT_TIMEOUT` / `CURLOPT_LOW_SPEED_LIMIT`: una connessione bloccata blocca l'upload per sempre.
- `GLoggingService`: i livelli sono invertiti (`_WARNING_=0 < _ERROR_=1 …`, con livello `ERROR` si vedono gli INFO ma non i WARNING); manca un `break` dopo `_CRITICAL_`.
- `ICacheManager.h:34`: `virtual void store(auto file) = 0;` è un template virtuale, *ill-formed*. L'header è morto ma viene installato.
- `TUSChunk(data, offset)`: il parametro si chiama `offset` ma contiene la dimensione.
- `extractHeaderValue` è una funzione libera globale con linkage esterno: rischio di collisioni di simboli. Andrebbe messa in un namespace anonimo.
- `CacheRepository::open()` lancia un'eccezione su JSON corrotto o UUID non valido, e non verifica i tipi dei campi.
- L'hash identificativo usa `std::hash<std::string>`, che non è stabile tra implementazioni o versioni ma viene persistito su disco. Inoltre, essendo un hash a 64 bit non crittografico, può avere collisioni.

---

## 4. Vulnerabilità di sicurezza

| ID | Gravità | Descrizione | Posizione |
|---|---|---|---|
| S1 | 🔴 **Critica** | **Verifica dei certificati TLS disattivata** (`CURLOPT_SSL_VERIFYPEER=0`, `CURLOPT_SSL_VERIFYHOST=0`) per *ogni* URL `https://`. Chiunque si trovi sul percorso di rete (MITM) può leggere i file caricati e il **bearer token**, o modificarli. Nessuna opzione per riattivarla | `HttpClient.cpp:75-78` |
| S2 | 🟠 Alta | **Esposizione dei dati in `/tmp`.** Il file viene copiato integralmente in chunk sotto `temp_directory_path()/TUS/...` con i permessi di default (dir `0755`, file `0644` con umask 022), quindi **leggibile da tutti gli utenti** di un sistema multiutente, e non viene mai cancellato (bug 15) | `FileChunker.cpp:45, 103-136` |
| S3 | 🟠 Alta | **Path prevedibili in directory condivisa (CWE-377/59).** `/tmp/<appName>/.cache.json` e `/tmp/TUS/<appName>/…` hanno nomi noti. Un utente locale può pre-creare la directory o un symlink e far scrivere o sovrascrivere file a scelta con i privilegi della vittima, oppure manomettere la cache (`filePath`, `uploadUrl`) e far caricare un file diverso su un server diverso quando la ripresa da cache verrà sistemata | `CacheRepository.cpp:23`, `FileChunker.cpp:45` |
| S4 | 🟡 Media | **Path traversal tramite `appName`**: il nome dell'app viene concatenato al path senza validazione (`"../.."`) | idem |
| S5 | 🟡 Media | **Header injection (CRLF).** Il nome del file finisce non codificato in `Content-Disposition` e `Upload-Metadata`, il token in `Authorization` e gli header custom passano senza validazione. Un nome file con `\r\n` (legale su Linux) può iniettare header | `TusClient.cpp:143-147`, `HttpClient.cpp:94-103` |
| S6 | 🟡 Media | **Il token viene inviato anche in chiaro su `http://`**, senza avviso, e a qualunque host risulti dalla concatenazione URL | `HttpClient.cpp:99-103` |
| S7 | 🟡 Bassa | **Protocolli non ristretti**: manca `CURLOPT_PROTOCOLS_STR "http,https"`, quindi un URL `file://`, `ftp://` o `gopher://` passato dall'applicazione viene accettato (SSRF, se l'URL è controllabile da terzi) | `HttpClient.cpp:86` |
| S8 | 🟡 Bassa | **Denial of service del processo host**: `LOG(FATAL)` in `critical()` termina l'applicazione. `google::InitGoogleLogging` chiamato dalla libreria va in abort se l'applicazione host ha già inizializzato glog | `GLoggingService.cpp:6, 38` |
| S9 | Info | MD5 come verificatore di integrità è accettabile contro la corruzione accidentale, non contro la manomissione. Per l'estensione checksum conviene usare `sha256` | `Md5Verifier.cpp` |
| S10 | Info | La libreria stampa su `stdout`/`stderr` (callback di default, `std::cerr` in `HttpClient`/`TusClient`/`CacheRepository`), con possibili fughe di header e URL nei log dell'host | vari |

---

## 5. Design rivedibile

1. **Gestione della memoria e del disco.** Oggi la pipeline è: file → copia completa in chunk su disco → caricamento **di tutti i chunk in RAM** (`loadChunks`) → `getChunks()` **copia l'intero vettore** a ogni PATCH (`TusClient.cpp:258`) → `getData()` copia → `std::string` copia → `Request` copia (più volte) → `m_buffer` copia. Per un file da N MB servono quindi ≥ 3·N MB tra RAM e disco, più copie O(n²). **Proposta:** eliminare i file chunk. Per ogni PATCH aprire il file sorgente, fare `seek` all'`Upload-Offset` del server e leggere `chunkSize` byte (oppure fare streaming con `CURLOPT_READFUNCTION`). Questo risolve anche S2, S3, il bug 7 e il bug 15.
2. **Dependency injection assente.** `TusClient` istanzia direttamente `HttpClient`, `CacheRepository`, `FileChunker` e `GLoggingService`. Le interfacce (`IHttpClient`, `IRepository`, `ILogger`) esistono ma non si possono iniettare, quindi i test di `TusClient` sono solo di integrazione (richiedono tusd + Mockoon). **Proposta:** un costruttore/builder che accetta le dipendenze, più unit test con `gmock` (già linkato).
3. **HttpClient pseudo-asincrono.** La coda con callback è sincrona (`execute()` blocca) ma ha la complessità di una coda condivisa tra thread. I callback eseguiti sotto lock e le eccezioni usate come controllo di flusso causano i bug 3, 8 e 9. **Proposta:** un'API sincrona semplice, `Response send(const Request&)` con `{status, headers, body, curlCode}` presi da `CURLINFO_RESPONSE_CODE`, più un flag atomico di abort controllato in `CURLOPT_XFERINFOFUNCTION`. Asincronia e thread restano a carico del `TusClient`, o di un `std::jthread` esplicito.
4. **Macchina a stati esplicita.** Oggi le transizioni (`READY→UPLOADING→PAUSED/CANCELED/FAILED/FINISHED`) sono sparse e non validate: per esempio `resume()` si può chiamare in qualunque stato e `stop()` fa anche pulizia della cache. Serve una funzione di transizione unica, protetta da mutex.
5. **API pubblica.** `using std::string; using std::filesystem::path;` negli header pubblici inquinano il namespace globale. `glog/logging.h`, `curl/curl.h`, `nlohmann/json.hpp` e `boost/uuid` sono esposti negli header, e il link è PUBLIC su tutto. Nomi di include generici (`config.h`, `http/Request.h`), perché la directory di include esportata è `include/ctus`. Enum con underscore iniziale/finale (`_GET`, `_INFO_`): i nomi `_X` con maiuscola sono riservati in C++. **Proposta:** PIMPL in `TusClient`, header pubblici minimi sotto `#include <ctus/...>`, ABI stabile.
6. **Logging.** La libreria non dovrebbe imporre glog né inizializzarlo. Meglio un `ILogger` iniettabile con un default no-op o su `stderr`, e glog come adapter opzionale.
7. **Cache.** Serve una posizione per-utente e privata (`$XDG_STATE_HOME/ctus`, `%LOCALAPPDATA%`), scritture atomiche (file temporaneo + `rename`), lock tra processi, e una chiave basata su hash stabile (SHA-256 di path canonico + URL + app + dimensione/mtime del file, per invalidare la cache se il file cambia).
8. **Conformità tus.** `Upload-Metadata` deve essere `key base64(value)`. `Content-Disposition` non ha senso nella POST tus. Mancano `Upload-Expires`, la gestione di `Tus-Max-Size`, la negoziazione delle estensioni tramite OPTIONS prima di usarle, e la gestione di 404/410 (upload scaduto: ripartire con una nuova POST) e 413/460.
9. **Retry con backoff.** `retry()` riparte da zero con una nuova POST. È più robusto un retry automatico con backoff esponenziale, che fa HEAD e riprende dall'offset del server (come i client tus ufficiali, `retryDelays`).

---

## 6. Build, CI e repository

- `lib/ctus/CMakeLists.txt:23-24`: `CTUS_SHARED` è definita **PRIVATE**. I consumatori Windows non ottengono `__declspec(dllimport)`, quindi la macro export non funziona per chi usa la DLL. Va spostata in `INTERFACE`/`PUBLIC`, e sui sistemi non Windows va aggiunto `-fvisibility=hidden` (oggi l'attributo `visibility("default")` non ha effetto).
- `CMakeLists.txt`: `include()`/`get_version` vengono chiamati prima di `cmake_minimum_required`. Il progetto si chiama ancora `tusclient` (anche `config.h` e `PROJECT_NAME`).
- `vcpkg.json`: `gtest` e `libzippp` sono dipendenze di runtime, mentre dovrebbero stare in una feature `tests`. `homepage` punta al vecchio repo.
- `ctusConfig.cmake.in`: manca `find_dependency(fmt)`, anche se `fmt::fmt` è linkato PUBLIC, quindi i consumatori falliscono al configure. Viene invece richiesto `libzippp`, che serve solo ai test. `find_dependency(Boost COMPONENTS uuid lexical_cast)` non corrisponde ai pacchetti `boost_uuid`/`boost_lexical_cast` usati nel build.
- CI: i workflow partono solo su `pull_request` e `release`, **mai su push a `main`** (i badge nel README puntano al vecchio repo). La logica `refs/heads/main → release` quindi non scatta mai. `tusproject/tusd:latest`, Mockoon `latest` e vcpkg `HEAD` non sono pinnati, quindi le build non sono riproducibili. Manca una matrice ASan/UBSan/TSan, così come un job clang-tidy/cppcheck e un test di consumo del pacchetto installato (`find_package(ctus)`).
- Test: solo integrazione, dipendenti da servizi esterni e con loop di attesa senza timeout (`waitUpload`). Non ci sono test per >2 GB (si possono fare con file sparsi), HTTP/2, 409, risposte malformate, ripresa tra due processi, Location assoluta/relativa o cancel con verifica della DELETE.
- Tooling Python: `os.system(f"vcpkg new … {self.project_name}")` (`vcpkg_initializer.py:47`) è iniettabile tramite il nome del progetto. È uno strumento solo per sviluppatori, ma conviene `subprocess.run([...])`. `requirements.txt` non ha versioni pinnate.
- README: cita `EasyLoggingService` (non più presente), `#include <tusclient/TusClient.h>` (path errato) e URL `libtusclient`. Non dichiara il limite HTTP/1.1 né quello di 2 GB.

---

## 7. Roadmap consigliata

**Fase 0: hotfix di sicurezza (subito, release patch)**
1. Riattivare la verifica TLS (default ON) con opzione esplicita `setInsecureSkipVerify()` e supporto a `CURLOPT_CAINFO`.
2. Limitare i protocolli a `http,https`; validare header e URL contro CR/LF; codificare `Upload-Metadata` in Base64.
3. Chunk e cache in directory private (`0700`) e cancellazione affidabile.

**Fase 1: correttezza (chiude #65 e #66)**
4. `HttpClient::send()` sincrono con `CURLINFO_RESPONSE_CODE` e parsing degli header case-insensitive; `curl_slist_free_all`; `CURLOPT_COPYPOSTFIELDS`; timeout e low-speed limit.
5. Tipi a 64 bit per offset, lunghezze e chunk size; `std::stoull` con validazione.
6. PATCH basata sull'offset del server, letta dal file sorgente (elimina i file chunk e la RAM O(N)).
7. Gestione esplicita di 409 (HEAD e riallineamento), 404/410 (nuovo upload), 4xx/5xx (retry con backoff).
8. Riparare la cache: `open()` all'avvio, salvataggio di location e offset dopo ogni PATCH, `resume()` reale tra processi.
9. Abort reale tramite flag atomico nel progress callback; stato protetto da mutex; inizializzazione di `m_retry`.

**Fase 2: design e qualità**
10. Dependency injection e unit test con gmock; CI con sanitizer, push su `main` e immagini pinnate.
11. PIMPL e header pubblici puliti; logging iniettabile senza glog obbligatorio, mai `LOG(FATAL)`.
12. Errori tipizzati (`std::expected<…, TusError>` oppure eccezioni documentate e coerenti).

**Fase 3: funzionalità (#11)**
13. Estensioni checksum (sha256), expiration, concatenation (upload paralleli), `creation-with-upload`, `creation-defer-length`.

---

## Appendice: riproduzione

Gli scenari marcati **[verificato]** sono stati eseguiti compilando i sorgenti di `lib/ctus/src` con `g++ 13 -std=c++20 -fsanitize=address,undefined` contro un server tus minimale in Python (HTTP/1.1, con risposta 409 opzionale):

| Scenario | Risultato osservato |
|---|---|
| `abortAll()` + `del()` + `execute()` (equivale a `cancel()`) | success callback non chiamato, nessuna DELETE ricevuta dal server |
| Callback d'errore che lancia, poi una nuova richiesta | callback d'errore chiamato 2 volte, nuova richiesta mai eseguita |
| `TusClient(app, url, file, 10000)` + `upload()` | `std::runtime_error: Chunks are empty` esce da `upload()` |
| Upload 12 MB, pausa al 25 %, distruzione del client | `.cache.json` con `tusId:""`, `uploadOffset:0` |
| Upload completato | 46 MB di chunk rimasti in `/tmp/TUS/...` (dir `0755`) |
| PATCH → 409 | nessun retry: stato `FAILED`, `upload()` restituisce `false` |
| Qualsiasi richiesta | LeakSanitizer: leak da `curl_slist_append` in `setupCURLRequest` |
