<div align="center">

<img src="docs/images/icon.png" width="96" alt="">

# Goggles Utils

[![Windows](https://github.com/vsserafim/goggles-utils/actions/workflows/windows.yml/badge.svg)](https://github.com/vsserafim/goggles-utils/actions/workflows/windows.yml) [![Android](https://github.com/vsserafim/goggles-utils/actions/workflows/android.yml/badge.svg)](https://github.com/vsserafim/goggles-utils/actions/workflows/android.yml) [![MIT](https://img.shields.io/badge/license-MIT-blue)](LICENSE)

[English](README.md) · [Português](README.pt-BR.md) · [Español](README.es.md) · [Français](README.fr.md) · **Italiano** · [Polski](README.pl.md) · [Deutsch](README.de.md)

</div>

**Goggles Utils** è un'app gratuita e open source che collega i DJI Goggles 3 al tuo PC con il solo cavo USB-C. Porta lo schermo del tuo PC dentro gli occhiali, mostra e registra sul PC ciò che mostrano gli occhiali e trasforma le registrazioni del DVR analogico in video belli da vedere. Funziona con **Tinkerglass** e con **Visor**, e LiveView funziona anche con il firmware originale DJI. Sui **Goggles N3** funziona anche VTX, con Tinkerglass e [PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3), una mod dello stesso autore.

<p align="center"><img src="docs/images/vtx.png" width="820" alt="VTX"><br><sub>VTX su Windows. Le immagini di questa pagina usano occhiali simulati e un volo disegnato, con l'app in inglese.</sub></p>

## Funzioni

### VTX: il tuo PC dentro gli occhiali

- **Che cosa inviare:** un intero schermo o la finestra di un programma, con un'anteprima di come appare negli occhiali.
- **Cambio al volo:** scegli un altro schermo o un'altra finestra senza interrompere la trasmissione.
- **Frame al secondo:** 50, 60, 100 o 120 fps, in 1080p. Sui Goggles N3, 60 o 120.
- **Bitrate:** da 10 a 50 Mb/s. L'app suggerisce quello giusto per gli fps.
- **Puntatore del mouse:** visibile negli occhiali, oppure no.
- **Barra delle applicazioni:** se vuoi, si nasconde da sola mentre invii un intero schermo.
- **Solo il contenuto della finestra:** senza la barra del titolo e i bordi.
- **Fps e bitrate negli occhiali:** nell'angolo dell'immagine, con la dimensione e il colore che scegli.
- **Nessuna distorsione:** uno schermo di qualsiasi dimensione entra negli occhiali senza essere deformato.
- **Numeri in tempo reale:** con Tinkerglass, i frame arrivati agli occhiali, quelli persi e il ritardo.
- **Prestazioni massime:** un profilo energetico della scheda NVIDIA, solo per questa app, che evita gli scatti.
- **Destinazione:** sui Goggles 3, Tinkerglass (PC Display) o Visor (PC Sim). Sui Goggles N3, Tinkerglass (PC Sim N3).

### LiveView: gli occhiali sul tuo PC

- **Immagine completa:** tutto ciò che mostrano gli occhiali, con l'OSD, in 1080p.
- **Schermo intero:** con F11 o un doppio clic.
- **Registrazione:** in MP4, esattamente ciò che gli occhiali hanno inviato, senza ricomprimere. Se il video si ferma e ritorna, la registrazione continua nello stesso file.
- **Sorgente:** Tinkerglass, senza nulla da configurare, o il firmware originale DJI, tramite la rete USB degli occhiali.
- **Riconnessione automatica** se il video si ferma.

### DVR: le registrazioni analogiche con una buona immagine

- **Tre immagini:** Migliorata, con meno rumore e più nitidezza; Migliorata con IA, di dimensioni doppie; oppure Originale di Visor.
- **NTSC e PAL:** video ad altezza completa, senza interlacciamento, a 59,94 o 50 fps.
- **Dimensione del file:** in base alla qualità, fino a senza perdite, al bitrate o a una dimensione massima, da 10 a 500 MB.
- **Un intero elenco in una volta:** trascina i file `VISR_…_UNPROCESSED.mp4` nella finestra. Gli originali non cambiano mai.
- **Limite di consumo** della scheda video, perché la conversione non sovraccarichi un UPS o una batteria portatile.

### L'app

- **Tutto insieme:** LiveView, VTX e DVR funzionano contemporaneamente, in una sola finestra.
- **Nell'area di notifica:** con la finestra chiusa, continua a trasmettere e a convertire.
- **7 lingue:** italiano, inglese, portoghese, spagnolo, francese, polacco e tedesco.
- **Riga di comando,** per gli script.
- **Nessun account, nessuna pubblicità e nessuna telemetria.**
- **Android, sperimentale:** LiveView e VTX su un telefono o un tablet, senza root. Lo schermo del dispositivo può diventare nero e fare da touchpad. Vedi la [guida per Android](android/README.md), in inglese.

### Altre immagini

| LiveView | DVR |
|---|---|
| <img src="docs/images/liveview.jpg" alt="LiveView"> | <img src="docs/images/dvr.png" alt="DVR"> |

<p align="center"><img src="docs/images/android-home.png" width="220" alt="Android"> <img src="docs/images/android-vtx.png" width="220" alt="VTX, Android"></p>

## Versioni testate

| Sugli occhiali | Versione | Che cosa è stato testato |
|---|---|---|
| Firmware DJI, Goggles 3 | 01.00.1600 | Quello supportato da Tinkerglass |
| **Tinkerglass** | 0.5.0-dev-965db8e0 | Tutto ciò che è nelle tre righe seguenti, il 25 dicembre 2026, su Windows 10 |
| Screen Cast | 0.6.1 | LiveView in 1080p a 30 fps per quasi 7 minuti, senza perdere alcun frame |
| PC Display | 0.7.0 | VTX in 1080p a 100 fps: 7.744 frame, nessuno perso, 3,6 ms dall'invio allo schermo |
| Entrambi insieme | – | Circa un minuto, senza perdite |
| Sorgente DJI, senza l'intervento di alcun mod | – | LiveView in 1080p a 30 fps |
| **Visor**, PC Sim | Numero non annotato, prova del 7 dicembre 2026 | VTX a 100 fps, ma con pcsim-vtx, l'app che ha preceduto questa. Goggles Utils ha trasmesso solo a un PC Sim simulato |
| **Visor**, DVR analogico | – | Due registrazioni NTSC intere convertite |
| **Goggles N3**, PC Sim N3 | 0.1.2, con il firmware DJI 01.00.0900 | VTX in 1080p a 120 fps, il 26 e il 27 dicembre 2026: 74.461 frame in 10 minuti, e gli occhiali non hanno segnalato perdite |

Gli occhiali sono quelli dell'autore. Su Windows 11, tutto ha funzionato con occhiali simulati. L'app per Android ha funzionato con Tinkerglass su questi occhiali, da un tablet con Android 17, ma non è stato misurato nulla. Se provi qualcosa che non è qui, [raccontaci com'è andata](https://github.com/vsserafim/goggles-utils/issues). La [guida per Windows](windows/README.md#measured-results), in inglese, ha tutti i numeri.

## Usi Visor?

Goggles Utils è stato scritto prima per il mod Visor, perché era quello che usavo. Poi sono passato a Tinkerglass, e quindi **non faccio più prove con Visor**. VTX verso PC Sim e la conversione del DVR sono ancora qui, e non intendo toglierli, ma una nuova versione di Visor può romperli senza che me ne accorga.

**Se usi Visor e vuoi aiutare a mantenere Goggles Utils compatibile con le sue prossime versioni, il tuo contributo è più che benvenuto.** Provare una nuova versione e raccontare che cosa è successo aiuta già molto. Per cominciare, [apri una issue](https://github.com/vsserafim/goggles-utils/issues) o leggi [CONTRIBUTING.md](CONTRIBUTING.md), in inglese.

## Hai una scheda AMD o Intel?

Ora VTX può usare anche queste, ma è **sperimentale e serve qualcuno che lo provi**. Non ho schede AMD né Intel. Ho potuto provare lo stesso percorso solo con il codificatore che il driver NVIDIA offre a Windows, trasmettendo a occhiali simulati, e lì ha funzionato bene quanto quello di sempre. Su una scheda AMD o Intel, e su occhiali veri, non l'ha ancora provato nessuno.

**Se hai una di queste schede, prova VTX e [apri una issue](https://github.com/vsserafim/goggles-utils/issues) raccontando com'è andata**, anche se ha funzionato tutto. Indica la scheda, il driver e gli occhiali, a quanti fotogrammi al secondo, e se l'immagine era fluida, con i colori giusti e senza ritardo. In **Diagnostica**, **Copia il log** contiene il codificatore e i suoi tempi: leggilo prima di pubblicarlo, perché le issue sono pubbliche. Prova a terra, mai in volo.

Non c'è niente da scegliere: l'app vede di quale scheda si tratta. LiveView funziona con qualsiasi scheda, e anche il DVR, tranne che nella qualità senza perdite.

## Prima di usarlo

Goggles Utils è un progetto indipendente e non ufficiale. Non è realizzato, approvato né avallato da DJI.

- **Non usare mai VTX mentre voli.** Sostituisce la visuale di volo negli occhiali con il tuo schermo. È pensato per l'uso a
  terra, per esempio con un simulatore.
- **Non pilotare guardando la finestra di LiveView.** Serve a chi assiste e per registrare, e può andare in ritardo,
  bloccarsi o interrompersi. Lo schermo del pilota sono gli occhiali.
- Collega il cavo e prepara tutto prima del decollo. Volare con gli occhiali non sostituisce il contatto visivo diretto con
  il drone: rispetta le regole del luogo in cui voli.
- **Usalo a tuo rischio e pericolo**, su occhiali che siano tuoi. Goggles Utils non installa nulla sugli occhiali.
  Tinkerglass e Visor, che servono per alcune funzioni, invece li modificano: questo può far decadere la garanzia, e i
  [termini di DJI](https://www.dji.com/terms) possono consentire a DJI di prendere provvedimenti contro il tuo account. Il
  software viene fornito senza alcuna garanzia.

## Che cosa serve

Un cavo dati USB-C, e:

| Funzione | Sugli occhiali | Sul PC |
|---|---|---|
| LiveView | [Tinkerglass](https://tinkerglass.org) con la sua mod **Screen Cast**, oppure niente oltre al firmware di DJI | Windows 10 2004 o successivo, a 64 bit |
| VTX | Tinkerglass con la sua mod **PC Display**, oppure Visor con **PC Sim**. Sui Goggles N3, Tinkerglass con la mod **[PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3)** | Windows 10 2004 o successivo, a 64 bit, e una scheda NVIDIA come scheda video principale, con il driver 570 o successivo. Le schede AMD e Intel sono [sperimentali](#hai-una-scheda-amd-o-intel) |
| DVR | Niente: lavora sui file della scheda di memoria | Windows 10 2004 o successivo, a 64 bit. Le immagini migliorate usano la scheda video |

Tinkerglass deve essere alla versione **0.5.0 o successiva**, con Screen Cast 0.5.0 e PC Display 0.6.0 o successivi. Al 25 dicembre
2026, il suo sito installa ancora la 0.4.0, che non funziona con Goggles Utils, e la 0.5.0 esiste solo in versioni di sviluppo,
come quella di [dev.tinkerglass.org](https://dev.tinkerglass.org) e quella della sua
[riga di comando](https://github.com/tinkerglass-org/tinkerglass#quick-start). LiveView da DJI e VTX verso Visor non hanno bisogno
di Tinkerglass.

Sui **Goggles N3** è stato provato solo VTX, da Windows, con PC Sim N3 0.1.2. LiveView da DJI non funziona su questi occhiali: il
loro menu non ha l'opzione necessaria.

L'app per Android richiede Android 10 o successivo, e non ha bisogno del root.

## Installazione su Windows

1. Scarica `goggles-utils-<versione>.exe` dalla pagina
   [Releases](https://github.com/vsserafim/goggles-utils/releases) e aprilo. Non chiede i diritti di amministratore.
2. L'installer non ha ancora una firma digitale, quindi Windows potrebbe mostrare «PC protetto da Windows». Controlla che il
   file provenga dalla pagina Releases e che il suo SHA-256 corrisponda a quello in `SHA256SUMS.txt` (`Get-FileHash <file>`
   in PowerShell), poi scegli **Ulteriori informazioni** ed **Esegui comunque**. Con Controllo intelligente delle app attivo,
   Windows 11 potrebbe bloccarlo, e non permette di autorizzare una singola app.

L'app si apre nella lingua di Windows. La casella nell'angolo in alto a destra permette di cambiarla.

L'app per Android è `goggles-utils-<versione>.apk`, nella stessa pagina. La [guida per Android](android/README.md#install), in
inglese, spiega come installarla.

Questo software usa codice di [FFmpeg](https://ffmpeg.org), distribuito con licenza
[LGPLv2.1 o successiva](windows/ffmpeg/COPYING.LGPLv2.1), come programma separato. Il codice sorgente di FFmpeg accompagna
ogni release.

## Primi passi

**Con Tinkerglass sui Goggles 3**, collega gli occhiali e aspetta che finiscano di avviarsi. Su Windows, fai clic su **Connetti** in
LiveView o su **Trasmetti** in VTX. Su Android, attiva **OTG Wired Connection** sugli occhiali, in Settings > About, e apri
**LiveView** o **VTX**. Screen Cast e PC Display si aprono da soli, e non c'è nessuna rete da configurare.

**Con i Goggles N3**, per VTX su Windows:

1. Installa la mod [PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3), collega il cavo e aspetta che gli occhiali
   finiscano di avviarsi.
2. Sugli occhiali, nella riga **tinkerglass** del menu, apri **Mods > PC Sim N3 > Open**.
3. In VTX, scegli **Goggles N3: Tinkerglass (PC Sim)** come destinazione. La prima volta, fai clic su **Configura la rete** e
   conferma la richiesta dei diritti di amministratore. Poi fai clic su **Trasmetti**. Il pulsante Indietro degli occhiali
   chiude PC Sim N3.

**Senza Tinkerglass**, sui Goggles 3:

1. Collega il cavo e, sugli occhiali, attiva **OTG Wired Connection**, in Settings > About.
2. Su Windows, la prima volta, fai clic su **Configura la rete** e conferma la richiesta dei diritti di amministratore.
3. Per LiveView, sugli occhiali, spingi indietro il pulsante 5D e attiva **Share Liveview to Mobile Device via Wi-Fi**: il
   video arriva via cavo, ma solo con questa opzione attiva. Se nessun drone è associato, attiva anche **Camera View
   Recording**, in Settings > Camera > Advanced Camera Settings. Poi, su Windows, scegli **DJI (rete USB)** come sorgente e
   fai clic su **Connetti**. Su Android, apri **LiveView**.
4. Per VTX, apri **More > PC Sim** sugli occhiali, con VisorSim chiuso sul PC. Poi, su Windows, scegli
   **Goggles 3: Visor (PC Sim)** come destinazione e fai clic su **Trasmetti**. Su Android, apri **VTX** e imposta **Destinazione** su
   **Visor (PC Sim)**.

**Per il DVR**, trascina i file dalla scheda di memoria nella finestra e fai clic su **Converti**. Gli originali non vengono
modificati.

Il resto è nelle guide (in inglese): **[Windows](windows/README.md)** e **[Android](android/README.md)**.

## Privacy

Non ci sono account, pubblicità né telemetria, e l'app non cerca aggiornamenti. Goggles Utils comunica solo con gli occhiali,
via USB, a meno che tu non inserisca un altro indirizzo per fare delle prove. Le registrazioni, le impostazioni e il log di
diagnostica restano sul tuo dispositivo finché non li condividi. Su Android, la VPN è locale e trasporta solo il traffico tra
l'app e gli occhiali, e il servizio di accessibilità del touchpad non può leggere lo schermo.

## Contribuire

Segnalazioni, traduzioni e codice sono benvenuti, in inglese o in portoghese: vedi [CONTRIBUTING.md](CONTRIBUTING.md). Le
novità di ogni versione sono in [CHANGELOG.md](CHANGELOG.md), e i problemi di sicurezza si segnalano come indicato in
[SECURITY.md](SECURITY.md).

| Cartella | Che cosa contiene |
|---|---|
| `windows/` | L'app e la riga di comando, in C++, con lo script di compilazione, l'installer e le traduzioni |
| `android/` | L'app, in Kotlin |
| `testing/` | Occhiali simulati, per fare prove senza quelli veri, in Python e Go, e un generatore di registrazioni del DVR |
| `docs/` | Le immagini di queste pagine |

Nel codice, i commenti sono in inglese. Molti nomi sono ancora in portoghese, la lingua dell'autore.

## Da dove viene

LiveView è nato come copia modificata di [knpuma/goggle-3-liveview](https://github.com/knpuma/goggle-3-liveview), risalente a
quando era sotto licenza MIT. VTX è nato come app separata, pcsim-vtx, dello stesso autore di questa. La conversione del DVR
è una riscrittura in C++ di [Visor-Mods/dvr-decoder](https://github.com/Visor-Mods/dvr-decoder), e le immagini Migliorata e
Migliorata con IA sono state aggiunte qui. Grazie ai loro autori, al progetto
[Tinkerglass](https://github.com/tinkerglass-org), che documenta i propri protocolli, e a
[third-eye](https://github.com/wllm-rbnt/third-eye).

## Licenza

[MIT](LICENSE). Ciò che proviene da terzi, con le relative licenze, è in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md),
che contiene anche note sui brevetti dei codec.

Questo lavoro non è stato autorizzato, sponsorizzato né approvato in altro modo da DJI, e non è affiliato a DJI, a Visor, al
progetto Tinkerglass o a NVIDIA, né avallato da loro. DJI e i nomi dei prodotti DJI sono marchi di SZ DJI Technology Co.,
Ltd. NVIDIA è un marchio e/o un marchio registrato di NVIDIA Corporation negli Stati Uniti e in altri paesi. Tutti gli altri
nomi appartengono ai rispettivi proprietari, e sono usati solo per dire con che cosa funziona questo software.
