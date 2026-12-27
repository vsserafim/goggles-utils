<div align="center">

<img src="docs/images/icon.png" width="96" alt="">

# Goggles Utils

[![Windows](https://github.com/vsserafim/goggles-utils/actions/workflows/windows.yml/badge.svg)](https://github.com/vsserafim/goggles-utils/actions/workflows/windows.yml) [![Android](https://github.com/vsserafim/goggles-utils/actions/workflows/android.yml/badge.svg)](https://github.com/vsserafim/goggles-utils/actions/workflows/android.yml) [![MIT](https://img.shields.io/badge/license-MIT-blue)](LICENSE)

[English](README.md) · [Português](README.pt-BR.md) · [Español](README.es.md) · [Français](README.fr.md) · [Italiano](README.it.md) · **Polski** · [Deutsch](README.de.md)

</div>

**Goggles Utils** to darmowa aplikacja open source, która łączy DJI Goggles 3 z komputerem samym kablem USB-C. Wyświetla ekran komputera w goglach, pokazuje i nagrywa na komputerze to, co pokazują gogle, i zamienia nagrania z analogowego DVR w dobrze wyglądające filmy. Działa z **Tinkerglassem** i z **Visorem**, a LiveView działa też z oryginalnym oprogramowaniem DJI. Na **Goggles N3** działa też VTX, z Tinkerglassem i [PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3), modem tego samego autora.

<p align="center"><img src="docs/images/vtx.png" width="820" alt="VTX"><br><sub>VTX w systemie Windows. Ilustracje na tej stronie pokazują symulowane gogle i narysowany lot, z aplikacją po angielsku.</sub></p>

## Funkcje

### VTX: komputer w goglach

- **Co wysłać:** cały ekran lub okno programu, z podglądem tego, jak wygląda w goglach.
- **Zmiana w locie:** wybierz inny ekran lub okno bez przerywania transmisji.
- **Klatki na sekundę:** 50, 60, 100 lub 120 kl./s, w 1080p. Na Goggles N3 – 60 lub 120.
- **Bitrate:** od 10 do 50 Mb/s. Aplikacja podpowiada właściwy dla danej liczby klatek.
- **Wskaźnik myszy:** widoczny w goglach albo nie.
- **Pasek zadań:** jeśli chcesz, sam się ukrywa podczas nadawania całego ekranu.
- **Tylko zawartość okna:** bez paska tytułu i ramek.
- **Kl./s i bitrate w goglach:** w rogu obrazu, w wybranym rozmiarze i kolorze.
- **Bez zniekształceń:** ekran dowolnej wielkości mieści się w goglach bez rozciągania.
- **Dane na żywo:** z Tinkerglassem widać klatki, które dotarły do gogli, klatki utracone i opóźnienie.
- **Maksymalna wydajność:** profil zasilania karty NVIDIA, tylko dla tej aplikacji, który zapobiega zacięciom.
- **Cel:** na Goggles 3 Tinkerglass (PC Display) lub Visor (PC Sim). Na Goggles N3 Tinkerglass (PC Sim N3).

### LiveView: gogle na komputerze

- **Pełny obraz:** wszystko, co pokazują gogle, razem z OSD, w 1080p.
- **Pełny ekran:** klawiszem F11 lub dwukrotnym kliknięciem.
- **Nagrywanie:** do MP4, dokładnie to, co wysłały gogle, bez ponownej kompresji. Jeśli obraz zniknie i wróci, nagranie jest kontynuowane w tym samym pliku.
- **Źródło:** Tinkerglass, bez żadnej konfiguracji, albo oryginalne oprogramowanie DJI, przez sieć USB gogli.
- **Automatyczne ponowne łączenie,** gdy obraz się zatrzyma.

### DVR: analogowe nagrania w dobrej jakości

- **Trzy rodzaje obrazu:** Ulepszony, z mniejszym szumem i większą ostrością; Ulepszony z AI, dwa razy większy; albo Oryginalny z Visora.
- **NTSC i PAL:** film o pełnej wysokości, bez przeplotu, 59,94 lub 50 kl./s.
- **Rozmiar pliku:** według jakości, aż do bezstratnej, według bitrate'u lub maksymalnego rozmiaru, od 10 do 500 MB.
- **Cała lista naraz:** przeciągnij pliki `VISR_…_UNPROCESSED.mp4` do okna. Oryginały nigdy się nie zmieniają.
- **Limit mocy** karty graficznej, żeby konwersja nie przeciążyła zasilacza UPS ani przenośnego akumulatora.

### Aplikacja

- **Wszystko naraz:** LiveView, VTX i DVR działają jednocześnie, w jednym oknie.
- **W zasobniku:** po zamknięciu okna aplikacja dalej nadaje i konwertuje.
- **7 języków:** polski, angielski, portugalski, hiszpański, francuski, włoski i niemiecki.
- **Wiersz poleceń,** do skryptów.
- **Bez kont, reklam i telemetrii.**
- **Android, eksperymentalnie:** LiveView i VTX na telefonie lub tablecie, bez roota. Ekran urządzenia może zgasnąć i służyć jako touchpad. Zobacz [przewodnik po Androidzie](android/README.md), po angielsku.

### Więcej ilustracji

| LiveView | DVR |
|---|---|
| <img src="docs/images/liveview.jpg" alt="LiveView"> | <img src="docs/images/dvr.png" alt="DVR"> |

<p align="center"><img src="docs/images/android-home.png" width="220" alt="Android"> <img src="docs/images/android-vtx.png" width="220" alt="VTX, Android"></p>

## Przetestowane wersje

| W goglach | Wersja | Co przetestowano |
|---|---|---|
| Oprogramowanie DJI, Goggles 3 | 01.00.1600 | To, które obsługuje Tinkerglass |
| **Tinkerglass** | 0.5.0-dev-965db8e0 | Wszystko z trzech kolejnych wierszy, 25 grudnia 2026 r., w systemie Windows 10 |
| Screen Cast | 0.6.1 | LiveView w 1080p przy 30 kl./s przez prawie 7 minut, bez utraty klatek |
| PC Display | 0.7.0 | VTX w 1080p przy 100 kl./s: 7744 klatki, żadna nie przepadła, 3,6 ms od wysłania do ekranu |
| Oba naraz | – | Około minuty, bez strat |
| Źródło DJI, bez udziału żadnego moda | – | LiveView w 1080p przy 30 kl./s |
| **Visor**, PC Sim | Numeru nie zapisano, test z 7 grudnia 2026 r. | VTX przy 100 kl./s, ale z pcsim-vtx, wcześniejszą aplikacją. Sam Goggles Utils nadawał tylko do symulowanego PC Sim |
| **Visor**, analogowy DVR | – | Przekonwertowano dwa całe nagrania NTSC |
| **Goggles N3**, PC Sim N3 | 0.1.2, z oprogramowaniem DJI 01.00.0900 | VTX w 1080p przy 120 kl./s, 26 i 27 grudnia 2026 r.: 74 461 klatek w 10 minut, a gogle nie zgłosiły żadnych strat |

To gogle autora. W systemie Windows 11 wszystko zadziałało z symulowanymi goglami. Aplikacja na Androida zadziałała z Tinkerglass na tych goglach, na tablecie z Androidem 17, ale niczego nie mierzono. Jeśli wypróbujesz coś, czego tu nie ma, [napisz, jak poszło](https://github.com/vsserafim/goggles-utils/issues). Wszystkie liczby są w [przewodniku po Windows](windows/README.md#measured-results), po angielsku.

## Używasz Visora?

Goggles Utils powstał najpierw dla moda Visor, bo to z niego korzystał autor. Autor przeszedł potem na Tinkerglass i **nie testuje już z Visorem**. VTX do PC Sim i konwersja DVR nadal tu są i nie ma planów ich usunięcia, ale nowa wersja Visora może je zepsuć i nikt tego nie zauważy.

**Jeśli używasz Visora i chcesz pomóc w utrzymaniu zgodności Goggles Utils z jego kolejnymi wersjami, zapraszamy do współpracy.** Już samo wypróbowanie nowej wersji i opisanie, co się stało, bardzo pomaga. Na początek [otwórz zgłoszenie](https://github.com/vsserafim/goggles-utils/issues) albo przeczytaj [CONTRIBUTING.md](CONTRIBUTING.md), po angielsku.

## Masz kartę AMD lub Intel?

VTX może teraz używać także ich, ale to funkcja **eksperymentalna i potrzebuje testerów**. Autor nie ma karty AMD ani Intel. Tę samą ścieżkę dało się sprawdzić tylko z koderem, który sterownik NVIDIA udostępnia systemowi Windows, z symulowanymi goglami, i tam działała równie dobrze jak zwykła. Na karcie AMD lub Intel i na prawdziwych goglach nikt jej jeszcze nie wypróbował.

**Jeśli masz taką kartę, wypróbuj VTX i [otwórz zgłoszenie](https://github.com/vsserafim/goggles-utils/issues) z opisem, jak poszło**, nawet jeśli wszystko zadziałało. Podaj kartę, sterownik i gogle, liczbę klatek na sekundę oraz to, czy obraz był płynny, miał właściwe kolory i nie był opóźniony. W **Diagnostyce** przycisk **Kopiuj dziennik** daje koder i jego czasy: przeczytaj dziennik przed publikacją, bo zgłoszenia są publiczne. Testuj na ziemi, nigdy podczas lotu.

Nie trzeba niczego wybierać: aplikacja sama rozpoznaje kartę. LiveView działa z każdą kartą, a DVR też, oprócz jakości bezstratnej.

## Zanim zaczniesz

Goggles Utils to niezależny, nieoficjalny projekt. Nie został stworzony ani zatwierdzony przez DJI i nie jest przez tę firmę
popierany.

- **Nigdy nie używaj VTX podczas lotu.** Zastępuje on obraz z lotu w goglach Twoim ekranem. Jest przeznaczony do użytku na
  ziemi, na przykład z symulatorem.
- **Nie pilotuj, patrząc w okno LiveView.** Jest ono przeznaczone dla widzów i do nagrywania, a obraz może się w nim
  opóźniać, zacinać lub znikać. Ekranem pilota są gogle.
- Podłącz kabel i przygotuj wszystko przed startem. Latanie w goglach nie zastępuje bezpośredniego kontaktu wzrokowego z
  dronem: przestrzegaj przepisów obowiązujących tam, gdzie latasz.
- **Używasz programu na własne ryzyko**, z goglami, które należą do Ciebie. Goggles Utils niczego w nich nie instaluje.
  Tinkerglass i Visor, których wymagają niektóre funkcje, modyfikują jednak gogle: może to spowodować utratę gwarancji, a
  [regulamin DJI](https://www.dji.com/terms) może pozwalać DJI na podjęcie działań wobec Twojego konta. Program jest
  udostępniany bez żadnej gwarancji.

## Czego potrzebujesz

Kabla USB-C, który przesyła dane, oraz:

| Funkcja | W goglach | Na komputerze |
|---|---|---|
| LiveView | [Tinkerglass](https://tinkerglass.org) i jego mod **Screen Cast** albo nic poza oryginalnym firmware'em DJI | Windows 10 2004 lub nowszy, 64-bitowy |
| VTX | Tinkerglass i jego mod **PC Display** albo Visor z **PC Sim**. Na Goggles N3 Tinkerglass z modem **[PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3)** | Windows 10 2004 lub nowszy, 64-bitowy, oraz karta NVIDIA jako główna karta graficzna, ze sterownikiem 570 lub nowszym. Karty AMD i Intel są [eksperymentalne](#masz-kartę-amd-lub-intel) |
| DVR | Nic: ta funkcja pracuje na plikach z karty pamięci | Windows 10 2004 lub nowszy, 64-bitowy. Ulepszone obrazy korzystają z karty graficznej |

Potrzebny jest Tinkerglass **0.5.0 lub nowszy**, z modami Screen Cast 0.5.0 i PC Display 0.6.0 lub nowszymi. Na dzień 25 grudnia
2026 r. jego strona nadal instaluje wersję 0.4.0, która nie działa z Goggles Utils, a 0.5.0 istnieje tylko w wersjach
rozwojowych, takich jak ta na [dev.tinkerglass.org](https://dev.tinkerglass.org) i ta w jego
[wierszu poleceń](https://github.com/tinkerglass-org/tinkerglass#quick-start). LiveView z DJI i VTX do Visora nie wymagają
Tinkerglassa.

Na **Goggles N3** przetestowano tylko VTX, z systemu Windows, z PC Sim N3 0.1.2. LiveView z DJI na nich nie działa: w ich menu nie
ma potrzebnej opcji.

Aplikacja na Androida wymaga Androida 10 lub nowszego i nie wymaga roota.

## Instalacja w systemie Windows

1. Pobierz `goggles-utils-<wersja>.exe` ze strony [Releases](https://github.com/vsserafim/goggles-utils/releases)
   i otwórz go. Instalator nie prosi o uprawnienia administratora.
2. Instalator nie jest jeszcze podpisany cyfrowo, więc Windows może pokazać komunikat „System Windows ochronił ten komputer”.
   Sprawdź, czy plik pochodzi ze strony Releases i czy jego SHA-256 zgadza się z podanym w `SHA256SUMS.txt`
   (`Get-FileHash <plik>` w PowerShell), a potem wybierz **Więcej informacji** i **Uruchom mimo to**. Przy włączonej
   Inteligentnej kontroli aplikacji (Smart App Control) Windows 11 może go zablokować, a wyjątku dla pojedynczej aplikacji
   nie da się dodać.

Program otwiera się w języku systemu Windows. Język zmienisz w polu w prawym górnym rogu.

Aplikacja na Androida to `goggles-utils-<wersja>.apk`, na tej samej stronie. [Przewodnik po Androidzie](android/README.md#install),
po angielsku, wyjaśnia, jak ją zainstalować.

Ten program używa kodu [FFmpeg](https://ffmpeg.org), na licencji [LGPLv2.1 lub późniejszej](windows/ffmpeg/COPYING.LGPLv2.1),
jako osobnego programu. Kod źródłowy FFmpeg jest dołączony do każdego wydania.

## Pierwsze kroki

**Z Tinkerglassem na Goggles 3** podłącz gogle i poczekaj, aż całkiem się uruchomią. W systemie Windows kliknij **Połącz** w LiveView lub
**Nadawaj** w VTX. Na Androidzie włącz w goglach **OTG Wired Connection**, w Settings > About, i otwórz **LiveView** lub
**VTX**. Screen Cast i PC Display otwierają się same, a sieci nie trzeba konfigurować.

**Z Goggles N3**, aby użyć VTX w systemie Windows:

1. Zainstaluj mod [PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3), podłącz kabel i poczekaj, aż gogle całkiem się
   uruchomią.
2. W goglach, w wierszu **tinkerglass** w menu, otwórz **Mods > PC Sim N3 > Open**.
3. W VTX wybierz cel **Goggles N3: Tinkerglass (PC Sim)**. Za pierwszym razem kliknij **Skonfiguruj sieć** i zaakceptuj monit o
   uprawnienia administratora. Następnie kliknij **Nadawaj**. Przycisk Wstecz w goglach zamyka PC Sim N3.

**Bez Tinkerglassa**, na Goggles 3:

1. Podłącz kabel i włącz w goglach **OTG Wired Connection**, w Settings > About.
2. W systemie Windows kliknij za pierwszym razem **Skonfiguruj sieć** i zaakceptuj monit o uprawnienia administratora.
3. Aby użyć LiveView, przesuń w goglach przycisk 5D do tyłu i włącz **Share Liveview to Mobile Device via Wi-Fi**: wideo
   idzie kablem, ale tylko gdy ta opcja jest włączona. Jeśli gogle nie są połączone z żadnym dronem, włącz też
   **Camera View Recording**, w Settings > Camera > Advanced Camera Settings. Następnie w systemie Windows wybierz źródło
   **DJI (sieć USB)** i kliknij **Połącz**. Na Androidzie otwórz **LiveView**.
4. Aby użyć VTX, otwórz w goglach **More > PC Sim**; VisorSim na komputerze musi być zamknięty. Następnie w systemie Windows
   wybierz cel **Goggles 3: Visor (PC Sim)** i kliknij **Nadawaj**. Na Androidzie otwórz **VTX** i zmień **Cel** na
   **Visor (PC Sim)**.

**W przypadku DVR** przeciągnij pliki z karty pamięci do okna i kliknij **Konwertuj**. Oryginały pozostają bez zmian.

Resztę znajdziesz w przewodnikach (po angielsku): **[Windows](windows/README.md)** i **[Android](android/README.md)**.

## Prywatność

Nie ma tu kont, reklam ani telemetrii, a program nie sprawdza dostępności aktualizacji. Goggles Utils komunikuje się tylko z
goglami, przez USB, chyba że wpiszesz inny adres do testów. Nagrania, ustawienia i dziennik diagnostyczny zostają na Twoim
urządzeniu, dopóki ich nie udostępnisz. Na Androidzie VPN jest lokalny i przenosi tylko ruch między aplikacją a goglami, a
usługa ułatwień dostępu, z której korzysta touchpad, nie może odczytywać ekranu.

## Jak pomóc

Zgłoszenia, tłumaczenia i kod są mile widziane, a pisać możesz po angielsku lub portugalsku: zobacz
[CONTRIBUTING.md](CONTRIBUTING.md). Zmiany w każdej wersji opisuje [CHANGELOG.md](CHANGELOG.md), a problemy z
bezpieczeństwem zgłaszaj zgodnie z [SECURITY.md](SECURITY.md).

| Folder | Zawartość |
|---|---|
| `windows/` | Program i narzędzie wiersza poleceń, w C++, ze skryptem kompilacji, instalatorem i tłumaczeniami |
| `android/` | Aplikacja, w Kotlinie |
| `testing/` | Symulowane gogle, do testów bez prawdziwych, w Pythonie i Go, oraz generator nagrań DVR |
| `docs/` | Ilustracje z tych stron |

Komentarze w kodzie są po angielsku. Wiele nazw jest nadal po portugalsku, w języku autora.

## Skąd się to wzięło

LiveView zaczął się jako zmodyfikowana kopia [knpuma/goggle-3-liveview](https://github.com/knpuma/goggle-3-liveview), z
czasów, gdy ten projekt był na licencji MIT. VTX zaczął się jako pcsim-vtx, osobna aplikacja autora Goggles Utils. Konwersja
DVR to [Visor-Mods/dvr-decoder](https://github.com/Visor-Mods/dvr-decoder) przepisany na C++, a obrazy Ulepszony i Ulepszony
z AI dodano w tym projekcie. Podziękowania dla ich autorów, dla projektu [Tinkerglass](https://github.com/tinkerglass-org),
który dokumentuje swoje protokoły, oraz dla [third-eye](https://github.com/wllm-rbnt/third-eye).

## Licencja

[MIT](LICENSE). To, co pochodzi od innych osób, wraz z licencjami, jest w [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md),
gdzie są też uwagi o patentach na kodeki.

Niniejszy projekt nie został autoryzowany, sponsorowany ani w inny sposób zatwierdzony przez DJI i nie jest powiązany z DJI,
Visorem, projektem Tinkerglass ani firmą NVIDIA, ani przez nie popierany. DJI i nazwy produktów DJI są znakami towarowymi SZ
DJI Technology Co., Ltd. NVIDIA jest znakiem towarowym i/lub zastrzeżonym znakiem towarowym NVIDIA Corporation w Stanach
Zjednoczonych i innych krajach. Wszystkie inne nazwy należą do odpowiednich właścicieli i są używane tylko po to, aby
wskazać, z czym działa ten program.
