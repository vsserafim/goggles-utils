<div align="center">

<img src="docs/images/icon.png" width="96" alt="">

# Goggles Utils

[![Windows](https://github.com/vsserafim/goggles-utils/actions/workflows/windows.yml/badge.svg)](https://github.com/vsserafim/goggles-utils/actions/workflows/windows.yml) [![Android](https://github.com/vsserafim/goggles-utils/actions/workflows/android.yml/badge.svg)](https://github.com/vsserafim/goggles-utils/actions/workflows/android.yml) [![MIT](https://img.shields.io/badge/license-MIT-blue)](LICENSE)

[English](README.md) · [Português](README.pt-BR.md) · [Español](README.es.md) · [Français](README.fr.md) · [Italiano](README.it.md) · [Polski](README.pl.md) · **Deutsch**

</div>

**Goggles Utils** ist eine kostenlose Open-Source-App, die die DJI Goggles 3 allein über das USB-C-Kabel mit dem PC verbindet. Sie bringt den Bildschirm des PCs in die Brille, zeigt und speichert am PC, was die Brille zeigt, und macht aus analogen DVR-Aufnahmen gut aussehende Videos. Sie funktioniert mit **Tinkerglass** und **Visor**, und LiveView funktioniert auch mit der originalen DJI-Firmware. Auf der **Goggles N3** funktioniert auch VTX, mit Tinkerglass und [PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3), einer Mod desselben Autors.

<p align="center"><img src="docs/images/vtx.png" width="820" alt="VTX"><br><sub>VTX unter Windows. Die Bilder auf dieser Seite zeigen eine simulierte Brille und einen gezeichneten Flug, mit der App auf Englisch.</sub></p>

## Funktionen

### VTX: der PC in der Brille

- **Was gesendet wird:** ein ganzer Bildschirm oder das Fenster eines Programms, mit einer Vorschau, wie es in der Brille aussieht.
- **Wechsel im Betrieb:** einen anderen Bildschirm oder ein anderes Fenster wählen, ohne die Übertragung zu unterbrechen.
- **Bilder pro Sekunde:** 50, 60, 100 oder 120 fps, in 1080p. Auf der Goggles N3 60 oder 120.
- **Bitrate:** von 10 bis 50 Mb/s. Die App schlägt die passende für die fps vor.
- **Mauszeiger:** in der Brille sichtbar oder nicht.
- **Taskleiste:** blendet sich auf Wunsch von selbst aus, solange ein ganzer Bildschirm gesendet wird.
- **Nur der Fensterinhalt:** ohne Titelleiste und Rahmen.
- **Fps und Bitrate in der Brille:** in der Ecke des Bildes, in der gewünschten Größe und Farbe.
- **Keine Verzerrung:** ein Bildschirm jeder Größe passt in die Brille, ohne gestreckt zu werden.
- **Live-Werte:** mit Tinkerglass die in der Brille angekommenen Bilder, die verlorenen und die Verzögerung.
- **Maximale Leistung:** ein Energieprofil der NVIDIA-Karte, nur für diese App, das Ruckler vermeidet.
- **Ziel:** auf der Goggles 3 Tinkerglass (PC Display) oder Visor (PC Sim). Auf der Goggles N3 Tinkerglass (PC Sim N3).

### LiveView: die Brille auf dem PC

- **Ganzes Bild:** alles, was die Brille zeigt, mit OSD, in 1080p.
- **Vollbild:** mit F11 oder einem Doppelklick.
- **Aufnahme:** als MP4, genau wie von der Brille gesendet, ohne neu zu komprimieren. Wenn das Video abbricht und zurückkommt, läuft die Aufnahme in derselben Datei weiter.
- **Quelle:** Tinkerglass, ganz ohne Einrichtung, oder die originale DJI-Firmware, über das USB-Netzwerk der Brille.
- **Automatische Wiederverbindung,** wenn das Video abbricht.

### DVR: analoge Aufnahmen in guter Qualität

- **Drei Bildvarianten:** Verbessert, mit weniger Rauschen und mehr Schärfe; Verbessert mit KI, in doppelter Größe; oder Visor-Original.
- **NTSC und PAL:** Video in voller Höhe, ohne Interlacing, mit 59,94 oder 50 fps.
- **Dateigröße:** nach Qualität, bis hin zu verlustfrei, nach Bitrate oder nach maximaler Größe, von 10 bis 500 MB.
- **Eine ganze Liste auf einmal:** die Dateien `VISR_…_UNPROCESSED.mp4` in das Fenster ziehen. Die Originale bleiben immer unverändert.
- **Leistungslimit** für die Grafikkarte, damit die Konvertierung keine USV und keinen tragbaren Akku überlastet.

### Die App

- **Alles zusammen:** LiveView, VTX und DVR funktionieren gleichzeitig, in einem Fenster.
- **Im Infobereich:** Bei geschlossenem Fenster wird weiter gesendet und konvertiert.
- **7 Sprachen:** Deutsch, Englisch, Portugiesisch, Spanisch, Französisch, Italienisch und Polnisch.
- **Kommandozeile,** für Skripte.
- **Kein Konto, keine Werbung, keine Telemetrie.**
- **Android, experimentell:** LiveView und VTX auf einem Smartphone oder Tablet, ohne Root. Der Bildschirm des Geräts kann schwarz werden und als Touchpad dienen. Siehe die [Android-Anleitung](android/README.md) auf Englisch.

### Weitere Bilder

| LiveView | DVR |
|---|---|
| <img src="docs/images/liveview.jpg" alt="LiveView"> | <img src="docs/images/dvr.png" alt="DVR"> |

<p align="center"><img src="docs/images/android-home.png" width="220" alt="Android"> <img src="docs/images/android-vtx.png" width="220" alt="VTX, Android"></p>

## Getestete Versionen

| Auf der Brille | Version | Was getestet wurde |
|---|---|---|
| DJI-Firmware, Goggles 3 | 01.00.1600 | Die von Tinkerglass unterstützte |
| **Tinkerglass** | 0.5.0-dev-965db8e0 | Alles in den nächsten drei Zeilen, am 25. Dezember 2026, unter Windows 10 |
| Screen Cast | 0.6.1 | LiveView in 1080p mit 30 fps, fast 7 Minuten lang, ohne ein verlorenes Bild |
| PC Display | 0.7.0 | VTX in 1080p mit 100 fps: 7.744 Bilder, keines verloren, 3,6 ms vom Senden bis zum Bildschirm |
| Beide gleichzeitig | – | Etwa eine Minute, ohne Verluste |
| Quelle DJI, ohne Beteiligung eines Mods | – | LiveView in 1080p mit 30 fps |
| **Visor**, PC Sim | Nummer nicht notiert, Test vom 7. Dezember 2026 | VTX mit 100 fps, aber mit pcsim-vtx, der Vorgänger-App. Goggles Utils selbst hat bisher nur an ein simuliertes PC Sim gesendet |
| **Visor**, analoger DVR | – | Zwei ganze NTSC-Aufnahmen konvertiert |
| **Goggles N3**, PC Sim N3 | 0.1.2, mit DJI-Firmware 01.00.0900 | VTX in 1080p mit 120 fps, am 26. und 27. Dezember 2026: 74.461 Bilder in 10 Minuten, und die Brille meldete keine Verluste |

Es ist die Brille des Autors. Unter Windows 11 lief alles mit einer simulierten Brille. Die Android-App lief mit Tinkerglass auf dieser Brille, auf einem Tablet mit Android 17, gemessen wurde dabei aber nichts. Wenn Sie etwas ausprobieren, das hier fehlt, [berichten Sie uns, wie es gelaufen ist](https://github.com/vsserafim/goggles-utils/issues). Alle Zahlen stehen in der [Windows-Anleitung](windows/README.md#measured-results) auf Englisch.

## Nutzen Sie Visor?

Goggles Utils wurde zuerst für den Mod Visor geschrieben, weil ich ihn benutzt habe. Inzwischen bin ich auf Tinkerglass umgestiegen und **teste nicht mehr mit Visor**. VTX an PC Sim und die DVR-Konvertierung sind weiterhin dabei, und ich habe nicht vor, sie zu entfernen, aber eine neue Version von Visor kann sie kaputt machen, ohne dass ich es merke.

**Wenn Sie Visor nutzen und helfen möchten, Goggles Utils mit den nächsten Versionen kompatibel zu halten, sind Sie herzlich willkommen.** Schon eine neue Version auszuprobieren und zu berichten, was passiert ist, hilft sehr. Für den Anfang [öffnen Sie ein Issue](https://github.com/vsserafim/goggles-utils/issues) oder lesen Sie [CONTRIBUTING.md](CONTRIBUTING.md) auf Englisch.

## Haben Sie eine AMD- oder Intel-Karte?

VTX kann jetzt auch diese Karten nutzen, das ist aber **experimentell und braucht Leute, die es testen**. Ich habe keine AMD- oder Intel-Karte. Testen konnte ich denselben Weg nur mit dem Encoder, den der NVIDIA-Treiber Windows anbietet, und mit einer simulierten Brille, und dort lief er so gut wie der übliche. Auf einer AMD- oder Intel-Karte und auf einer echten Brille hat ihn noch niemand ausprobiert.

**Wenn Sie eine dieser Karten haben, probieren Sie VTX aus und [öffnen Sie ein Issue](https://github.com/vsserafim/goggles-utils/issues) mit einem kurzen Bericht**, auch wenn alles funktioniert hat. Nennen Sie Karte, Treiber und Brille, die Bilder pro Sekunde und ob das Bild flüssig, farbrichtig und ohne Verzögerung war. Unter **Diagnose** enthält **Protokoll kopieren** den Encoder und seine Zeiten: Lesen Sie es vor dem Veröffentlichen, denn Issues sind öffentlich. Testen Sie am Boden, nie im Flug.

Auszuwählen gibt es nichts: Die App erkennt die Karte. LiveView läuft mit jeder Karte, und der DVR auch, außer in der verlustfreien Qualität.

## Vor der Verwendung

Goggles Utils ist ein unabhängiges, inoffizielles Projekt. Es stammt nicht von DJI und wird von DJI weder genehmigt noch
befürwortet.

- **Verwenden Sie VTX niemals beim Fliegen.** Es ersetzt das Flugbild in der Brille durch Ihren Bildschirm. Es ist für den
  Einsatz am Boden gedacht, zum Beispiel mit einem Simulator.
- **Fliegen Sie nicht mit Blick auf das LiveView-Fenster.** Es ist für Zuschauer und zum Aufnehmen da und kann verzögert
  sein, einfrieren oder abbrechen. Die Anzeige für den Piloten ist die Brille.
- Schließen Sie das Kabel an und richten Sie alles ein, bevor Sie abheben. Das Fliegen mit Brille ersetzt nicht die direkte
  Sichtverbindung zur Drohne: Halten Sie sich an die Regeln, die dort gelten, wo Sie fliegen.
- **Verwenden Sie es auf eigenes Risiko**, mit einer Brille, die Ihnen gehört. Goggles Utils installiert nichts darauf.
  Tinkerglass und Visor, die für einige Funktionen nötig sind, verändern die Brille dagegen: Dadurch kann die Garantie
  erlöschen, und die [Nutzungsbedingungen von DJI](https://www.dji.com/terms) erlauben es DJI möglicherweise, Maßnahmen gegen
  Ihr Konto zu ergreifen. Die Software wird ohne Gewährleistung bereitgestellt.

## Was Sie brauchen

Ein USB-C-Kabel, das Daten überträgt, und:

| Funktion | Auf der Brille | Am PC |
|---|---|---|
| LiveView | [Tinkerglass](https://tinkerglass.org) mit der Mod **Screen Cast** oder nichts außer der DJI-eigenen Firmware | Windows 10 2004 oder neuer, 64 Bit |
| VTX | Tinkerglass mit der Mod **PC Display** oder Visor mit **PC Sim**. Auf der Goggles N3 Tinkerglass mit der Mod **[PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3)** | Windows 10 2004 oder neuer, 64 Bit, und eine NVIDIA-Karte als primäre Grafikkarte, mit Treiber 570 oder neuer. AMD- und Intel-Karten sind [experimentell](#haben-sie-eine-amd--oder-intel-karte) |
| DVR | Nichts: Es werden Dateien von der Speicherkarte verarbeitet | Windows 10 2004 oder neuer, 64 Bit. Die verbesserten Bilder nutzen die Grafikkarte |

Nötig ist Tinkerglass **0.5.0 oder neuer**, mit Screen Cast 0.5.0 und PC Display 0.6.0 oder neuer. Am 25. Dezember 2026
installiert die Website noch 0.4.0, das mit Goggles Utils nicht funktioniert. 0.5.0 gibt es bisher nur als Entwicklungsversion,
zum Beispiel auf [dev.tinkerglass.org](https://dev.tinkerglass.org) und über die
[Kommandozeile](https://github.com/tinkerglass-org/tinkerglass#quick-start) von Tinkerglass. LiveView von DJI und VTX an Visor
brauchen kein Tinkerglass.

Auf der **Goggles N3** wurde nur VTX getestet, von Windows aus, mit PC Sim N3 0.1.2. LiveView von DJI funktioniert dort nicht: Im
Menü dieser Brille fehlt die nötige Option.

Die Android-App braucht Android 10 oder neuer, aber keinen Root-Zugriff.

## Installation unter Windows

1. Laden Sie `goggles-utils-<Version>.exe` von der Seite
   [Releases](https://github.com/vsserafim/goggles-utils/releases) herunter und öffnen Sie die Datei. Sie verlangt keine
   Administratorrechte.
2. Der Installer ist noch nicht digital signiert, deshalb zeigt Windows möglicherweise „Der Computer wurde durch Windows
   geschützt“ an. Prüfen Sie, ob die Datei von der Seite Releases stammt und ob ihr SHA-256 mit dem in `SHA256SUMS.txt`
   übereinstimmt (`Get-FileHash <Datei>` in der PowerShell), und wählen Sie dann **Weitere Informationen** und **Trotzdem
   ausführen**. Ist Smart App Control aktiviert, kann Windows 11 den Installer blockieren, und es gibt keine Möglichkeit,
   eine einzelne App zuzulassen.

Die App öffnet sich in der Sprache von Windows. Mit dem Feld oben rechts wechseln Sie die Sprache.

Die Android-App ist `goggles-utils-<Version>.apk` auf derselben Seite. Wie man sie installiert, steht in der
[Android-Anleitung](android/README.md#install) auf Englisch.

Diese Software verwendet Code von [FFmpeg](https://ffmpeg.org), lizenziert unter der
[LGPLv2.1 oder einer späteren Version](windows/ffmpeg/COPYING.LGPLv2.1), als separates Programm. Der Quellcode von FFmpeg
liegt jedem Release bei.

## Erste Schritte

**Mit Tinkerglass auf der Goggles 3** schließen Sie die Brille an und warten, bis sie fertig gestartet ist. Unter Windows klicken Sie in
LiveView auf **Verbinden** oder in VTX auf **Übertragen**. Unter Android aktivieren Sie auf der Brille unter Settings > About
die Option **OTG Wired Connection** und öffnen **LiveView** oder **VTX**. Screen Cast und PC Display öffnen sich von selbst,
und ein Netzwerk müssen Sie nicht einrichten.

**Mit der Goggles N3**, für VTX unter Windows:

1. Installieren Sie die Mod [PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3), schließen Sie das Kabel an und warten Sie,
   bis die Brille fertig gestartet ist.
2. Öffnen Sie auf der Brille in der Menüzeile **tinkerglass** den Punkt **Mods > PC Sim N3 > Open**.
3. Wählen Sie in VTX als Ziel **Goggles N3: Tinkerglass (PC Sim)**. Klicken Sie beim ersten Mal auf **Netzwerk einrichten** und
   bestätigen Sie die Windows-Abfrage nach Administratorrechten. Klicken Sie dann auf **Übertragen**. Die Zurück-Taste der
   Brille schließt PC Sim N3.

**Ohne Tinkerglass**, auf der Goggles 3:

1. Schließen Sie das Kabel an und aktivieren Sie auf der Brille unter Settings > About die Option **OTG Wired Connection**.
2. Unter Windows klicken Sie beim ersten Mal auf **Netzwerk einrichten** und bestätigen die Windows-Abfrage nach
   Administratorrechten.
3. Für LiveView drücken Sie auf der Brille die 5D-Taste nach hinten und aktivieren **Share Liveview to Mobile Device via
   Wi-Fi**: Das Video kommt über das Kabel, aber nur, wenn diese Option aktiv ist. Ist keine Drohne gekoppelt, aktivieren
   Sie unter Settings > Camera > Advanced Camera Settings auch **Camera View Recording**. Wählen Sie dann unter Windows als
   Quelle **DJI (USB-Netzwerk)** und klicken Sie auf **Verbinden**. Unter Android öffnen Sie **LiveView**.
4. Für VTX öffnen Sie auf der Brille **More > PC Sim**; VisorSim muss dabei auf dem PC geschlossen sein. Wählen Sie dann
   unter Windows als Ziel **Goggles 3: Visor (PC Sim)** und klicken Sie auf **Übertragen**. Unter Android öffnen Sie **VTX** und
   stellen **Ziel** auf **Visor (PC Sim)**.

**Für den DVR** ziehen Sie die Dateien von der Speicherkarte in das Fenster und klicken auf **Konvertieren**. Die Originale
bleiben unverändert.

Alles Weitere steht in den Anleitungen (auf Englisch): **[Windows](windows/README.md)** und **[Android](android/README.md)**.

## Datenschutz

Es gibt keine Konten, keine Werbung und keine Telemetrie, und es wird nicht nach Updates gesucht. Goggles Utils kommuniziert
nur mit der Brille, über USB, es sei denn, Sie geben zum Testen eine andere Adresse ein. Aufnahmen, Einstellungen und das
Diagnoseprotokoll bleiben auf Ihrem Gerät, bis Sie sie teilen. Unter Android ist das VPN lokal und überträgt nur den
Datenverkehr zwischen der App und der Brille, und der Bedienungshilfen-Dienst des Touchpads kann den Bildschirm nicht
auslesen.

## Mithelfen

Rückmeldungen, Übersetzungen und Code sind willkommen; schreiben Sie auf Englisch oder Portugiesisch: siehe
[CONTRIBUTING.md](CONTRIBUTING.md). Was sich in den einzelnen Versionen geändert hat, steht in [CHANGELOG.md](CHANGELOG.md),
und Sicherheitsprobleme melden Sie bitte wie in [SECURITY.md](SECURITY.md) beschrieben.

| Ordner | Inhalt |
|---|---|
| `windows/` | Die App und die Kommandozeile, in C++, mit dem Build-Skript, dem Installer und den Übersetzungen |
| `android/` | Die App, in Kotlin |
| `testing/` | Eine simulierte Brille zum Testen ohne die echte, in Python und Go, und ein Generator für DVR-Aufnahmen |
| `docs/` | Die Bilder dieser Seiten |

Im Code sind die Kommentare auf Englisch. Viele Namen sind noch auf Portugiesisch, der Sprache des Autors.

## Woher es kommt

LiveView begann als modifizierte Kopie von [knpuma/goggle-3-liveview](https://github.com/knpuma/goggle-3-liveview), aus der
Zeit, als jenes Projekt unter der MIT-Lizenz stand. VTX begann als eigenständige App, pcsim-vtx, vom Autor dieser App. Die
DVR-Konvertierung ist eine Neufassung von [Visor-Mods/dvr-decoder](https://github.com/Visor-Mods/dvr-decoder) in C++, und die
Bilder „Verbessert“ und „Verbessert mit KI“ sind hier hinzugekommen. Danke an die jeweiligen Autoren, an das Projekt
[Tinkerglass](https://github.com/tinkerglass-org), das seine Protokolle dokumentiert, und an
[third-eye](https://github.com/wllm-rbnt/third-eye).

## Lizenz

[MIT](LICENSE). Was von anderen stammt, steht mit den Lizenzen in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md), wo es
auch Hinweise zu Codec-Patenten gibt.

Dieses Werk wurde von DJI weder autorisiert noch gesponsert noch anderweitig genehmigt, und es ist weder mit DJI, Visor, dem
Projekt Tinkerglass oder NVIDIA verbunden noch wird es von ihnen befürwortet. DJI und die Namen der DJI-Produkte sind Marken
der SZ DJI Technology Co., Ltd. NVIDIA ist eine Marke und/oder eingetragene Marke der NVIDIA Corporation in den USA und
anderen Ländern. Alle anderen Namen gehören ihren jeweiligen Inhabern und werden nur verwendet, um anzugeben, womit diese
Software funktioniert.
