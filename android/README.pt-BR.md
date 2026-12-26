# Goggles Utils para Android

[English](README.md) · **Português**

Um aplicativo só para os DJI Goggles 3 no USB-C do celular ou do tablet, sem root e sem o DJI Fly:

| | O que faz |
|---|---|
| **LiveView** | Mostra e grava no aparelho o que os óculos mostram |
| **VTX** | Mostra a tela do aparelho dentro dos óculos, e a tela do próprio aparelho pode ficar preta e servir de touchpad |

**Este aplicativo é experimental.** Com o Tinkerglass, ele já funcionou em óculos de verdade. O LiveView da DJI e o VTX para o Visor
funcionaram neles em dois aplicativos anteriores, separados, e neste só contra óculos simulados. Os detalhes estão em
[O que já foi testado](#o-que-já-foi-testado), e [contar como foi](https://github.com/vsserafim/goggles-utils/issues) nos seus óculos
ajuda muito.

**Nunca use o VTX voando**: ele troca a imagem do voo nos óculos pela sua tela. Leia primeiro
[Antes de usar](../README.pt-BR.md#antes-de-usar).

## Requisitos

- Android 10 ou mais novo. O touchpad pede o Android 14 ou mais novo.
- Os DJI Goggles 3 e um cabo USB-C que passe dados. Nenhum outro modelo de óculos foi testado.
- Para o LiveView, o [Tinkerglass](https://tinkerglass.org) com o mod **Screen Cast**, ou nada além do firmware da própria DJI.
- Para o VTX, o Tinkerglass com o mod **PC Display**, ou o mod Visor com o **More > PC Sim** aberto.

As versões do Tinkerglass e dos mods dele são as mesmas [do Windows](../README.pt-BR.md#o-que-é-preciso): 0.5.0 ou mais novo.

As telas se ajustam à largura da janela, e por isso também servem num tablet, na
vertical, na horizontal ou com a tela dividida.

A interface segue a língua do aparelho: inglês, português, espanhol, francês, italiano, polonês ou alemão. No Android 13 ou mais novo,
dá para escolher outra só para este aplicativo, nas configurações do Android.

## Instalar

Baixe o `goggles-utils-<versão>.apk` dos [Releases](https://github.com/vsserafim/goggles-utils/releases) e confira se o SHA-256 dele
bate com o do `SHA256SUMS.txt`. Depois, instale pelo adb, com a depuração USB ou sem fio ligada. Nos aparelhos da Samsung, desligue
antes o Bloqueador automático.

    adb install -r goggles-utils-<versão>.apk

Se você quiser o touchpad, mais um comando deixa o aplicativo ligar e desligar sozinho o serviço de acessibilidade dele:

    adb shell pm grant --user 0 br.eti.serafim.gogglesutils android.permission.WRITE_SECURE_SETTINGS

Vale até o aplicativo ser desinstalado. Sem isso tudo funciona, mas é você quem liga o serviço, nas configurações de Acessibilidade,
antes de cada transmissão com o touchpad.

Pelo gerenciador de arquivos, o Android pode recusá-lo: o Google Play Protect bloqueou assim um dos aplicativos anteriores. Pelo adb, ele
entrou. Um APK que você [compilou](#compilar) tem outra chave: desinstale um antes de instalar o outro.

Na primeira vez, o Android faz algumas perguntas. Quando você liga os óculos, ele pergunta se deve abrir o aplicativo: escolha
**sempre**, e daí em diante a reconexão não pergunta mais nada. Quando você transmite, ele pede para permitir a captura da tela e, só
para o Visor, a VPN.

## Usar

**A ordem importa.** Primeiro ligue os óculos ao aparelho com o cabo e então, com o cabo posto, ative neles **OTG Wired Connection**,
em Settings > About. Feche o DJI Fly e os outros aplicativos que usem os óculos, e também a página do Tinkerglass no navegador, se ela
estiver conectada a eles.

Ao pôr o cabo, o aplicativo abre sozinho na última função que você usou, e o Voltar leva à tela de início, com a outra. **O cabo serve
a uma função de cada vez**: durante uma transmissão, o LiveView oferece pará-la antes. Com uma função em andamento, tirar e pôr o cabo
não muda a tela: ela volta sozinha.

### LiveView

**Com o Tinkerglass**, o Screen Cast abre sozinho nos óculos, e não há nada para ativar. Se ele não está instalado, recusa a conexão ou
não responde três vezes seguidas, o aplicativo diz por quê e segue com o LiveView da DJI, abaixo, até o cabo ser tirado. Se quem está
com os óculos fecha o Screen Cast, o aplicativo para e espera você tocar em **Conectar**.

**Sem o Tinkerglass**, nos óculos, empurre o botão 5D para trás e ative **Share Liveview to Mobile Device via Wi-Fi**: o vídeo vem pelo
cabo, mas só com ele ativado. Sem drone vinculado, ative também **Camera View Recording**, em Settings > Camera > Advanced Camera
Settings.

O vídeo ocupa a tela toda, e um toque mostra os controles. No celular, a tela fica sempre na horizontal. Num tablet com o Android 16
ou mais novo, que não deixa o aplicativo escolher, ela também fica na vertical, com o botão de gravar embaixo do vídeo. Sem vídeo, a
tela diz o que falta. Sair da tela encerra a sessão e salva a gravação, e voltar conecta de novo.

**Gravar** faz um MP4 em Filmes/Goggles Utils, na galeria:

- Um minuto ocupa até uns 230 MB. Antes de 4 GB, o limite do gravador de MP4 do Android, um arquivo acaba e outro começa, sem perder
  quadros. Isso dá uma troca a cada 15 minutos, mais ou menos.
- Se a conexão cai, o arquivo é salvo, e a gravação segue em outro se o vídeo volta em 30 segundos.
- Com menos de 500 MB livres, ela não começa. Se o espaço livre cai a 200 MB, ela para sozinha e fica salva.
- Um aparelho que não codifica no ritmo dos óculos grava menos quadros, e o aplicativo diz quantos faltam.

Os óculos também podem comandar o USB, com o OTG Wired Connection desligado, como para o DJI Fly. O aplicativo fala com eles assim
também, mas esse lado ainda não mostrou o vídeo de óculos de verdade.

### VTX

O **Destino**, no alto, é para onde a tela vai: **Tinkerglass (PC Display)**, que é o padrão e abre sozinho nos óculos, ou **Visor (PC
Sim)**, para o qual você antes abre neles o **More > PC Sim**. Então escolha:

- **Transmitir a tela**: permita a captura da tela inteira, e abra o que você quer ver nos óculos.
- **Transmitir com a tela preta, como touchpad**: o mesmo, mas a tela do aparelho escurece, e os toques nela movem um cursor que só os
  óculos mostram.
- **Transmitir o vídeo da prova**: para descobrir se um problema vem do cabo ou da captura da tela. Uma barra branca atravessa a
  imagem, com o número do quadro no meio. O vídeo não está no repositório, e o botão só aparece nas compilações que o têm.

Se você não deu a permissão pelo adb, o botão do touchpad leva antes às configurações de Acessibilidade. Ligue lá **Goggles Utils: a
tela preta, como touchpad**, volte e toque no botão de novo. Se o Android não deixar ligar, abra as informações do aplicativo, os três
pontos e **Permitir configurações restritas**.

Quando o Android perguntar o que capturar para o touchpad, um aplicativo só ou a tela inteira, os dois servem:

| | Um aplicativo só | A tela inteira |
|---|---|---|
| Nos óculos | Todas as cores, mas só esse aplicativo | Tudo, com menos tons |
| No aparelho | Preto de verdade | Quase preto |

| Gesto | O que faz |
|---|---|
| Um dedo | Move o cursor. Um toque clica, e segurar meio segundo parado é o toque longo |
| Dois dedos | Rolam. Um toque dos dois volta |
| Três dedos | Mostram de novo a tela do aparelho. **Voltar ao touchpad**, no aplicativo, a escurece outra vez |

O cursor some com 5 segundos sem toque. A cor dele se escolhe em **Cor do cursor do touchpad**, na mesma tela.

Durante a transmissão, a tela mostra a taxa e, com o Tinkerglass, o que os óculos dizem: os quadros que mostraram, quanto levaram para
decodificá-los, o atraso do envio à tela e os quadros perdidos.

Limites:

- **Sem som**, e só em 1080p, a 60 quadros/s e 20 Mb/s.
- **O que um aplicativo protege contra a captura sai preto.** Num teste, a Netflix e o Disney+ saíram pretos, e o YouTube funcionou.
- **Bloquear o aparelho encerra a captura**, e a transmissão para. A tela fica acesa, esmaecida, enquanto o aplicativo transmite. Cada
  começo pede a captura de novo.
- **O Android só deixa uma VPN ligada de cada vez**, e a transmissão para o Visor usa uma. Para o Tinkerglass, não.
- **Alguns aplicativos de banco não abrem com o serviço de acessibilidade do touchpad ligado.** O aplicativo o desliga no fim da
  transmissão.

## Diagnóstico

**Compartilhar diagnóstico** copia o registro das duas funções para Download/Goggles Utils e o oferece a outro aplicativo. Ele tem o
modelo do aparelho e a versão do Android, e não tem números de série nem endereços Ethernet. Até você tocar nesse botão, fica no
armazenamento privado do aplicativo, com até cerca de 1 MB. Se o aplicativo cair, ele avisa na abertura seguinte, e o registro tem o
motivo.

As mesmas linhas saem no `adb logcat -s GogglesUtils`. Os óculos ocupam o USB do aparelho, então, com eles ligados, use a depuração sem
fio. O registro é sempre em inglês:

| Linha | O que diz |
|---|---|
| `The goggles showed up on USB` ou `showed up as the USB host` | De que lado do cabo o aparelho ficou, e o que o aplicativo abriu |
| `interface 0 free` ou `taken from the system driver` | Se o kernel do Android tinha tomado a rede dos óculos |
| `Tinkerglass link on interface …` | O aplicativo está falando com o Tinkerglass, e por qual das duas interfaces dele |
| `LiveView: Going on without Tinkerglass` | A linha de antes diz por quê. Dali em diante, é o LiveView da DJI |
| `LiveView: Screen Cast is open, and has sent no picture so far` | O Screen Cast abriu, mas os óculos não têm imagem para dar a ele |
| `LiveView: … pictures received, and … did not fit through USB` | A sessão inteira do Screen Cast |
| `LiveView: The goggles confirmed the session and sent no video` | A rede funciona. O compartilhamento deve estar desligado nos óculos |
| `LiveView: The video stopped arriving` | Dois segundos sem vídeo. O aplicativo o pediu de novo |
| `LiveView: Reception: … incomplete units so far` | A taxa, e o vídeo perdido antes de chegar ao aplicativo. Se cresce, a leitura do USB está lenta |
| `LiveView: First image from <decodificador>` | Que decodificador abriu o vídeo, e em quanto tempo |
| `LiveView: <decodificador> took … pictures and showed no image` | Esse decodificador não serviu, e o aplicativo tenta o seguinte |
| `LiveView: Video: … from the cable to the screen, … ms on average` | Da chegada de um quadro pelo USB à entrega dele à tela |
| `LiveView: Goggles-….mp4: … images, … of them whole` | O que há no arquivo, e para quantos pontos dele um player consegue pular |
| `VTX: the goggles are ready, transmitting, … s after the drop` | Os óculos aceitaram, e quanto a volta levou |
| `VTX: bad second at … s` | Um segundo com menos de 57 quadros, com o maior intervalo e o maior quadro dele, e o que o Tinkerglass mediu nos óculos |
| `VTX: the goggles showed … frames and lost …` | A transmissão inteira, pelo que o PC Display contou |
| `VTX: Cable: …` ou `VTX: PC Sim: …` | Por que a transmissão não está andando, e em qual dos dois ela parou |
| `VTX: … CRITERION MET` | Dez minutos sem queda nem segundo ruim, com a média em 59,4 quadros/s ou mais |

## Como funciona

O código está em `src/main/kotlin/br/eti/serafim/gogglesutils/`, com uma pasta para o cabo, uma para o Tinkerglass e uma para cada
função. Fora delas fica o que as funções dividem: a tela de início (`HomeActivity.kt`), as licenças (`LicensesActivity.kt`), o visual
(`Visual.kt`), o registro (`DiagnosticLog.kt`) e os textos, que a tela mostra traduzidos e o registro guarda em inglês (`UiText.kt`). Os
comentários são em inglês, e muitos nomes ainda são em português.

### O cabo, das duas funções

Os óculos são o aparelho USB `2CA3:0020`, e o aplicativo o toma pela API de USB do Android. Há dois jeitos de falar com eles:

- **A ligação do Tinkerglass**, duas interfaces da classe `FF/54/01`, iguais entre si. O aplicativo toma a última que está livre.
- **A rede dos óculos**, para o Visor e para o LiveView da DJI: uma placa RNDIS, a classe `E0/01/03`. O kernel comum do Android não tem
  o driver dela, e um aplicativo comum também não pode dar endereço a uma placa de rede. Então o aplicativo fala o RNDIS, o ARP e o IP
  ele mesmo.

| `cable/` | O que tem |
|---|---|
| `UsbGoggles.kt` | O USB do Android: achar os óculos, abri-los para uma função de cada vez, e oito leituras sempre na fila |
| `UsbLinkPipe.kt` | As interfaces da ligação do Tinkerglass |
| `UsbCablePipe.kt` | As interfaces da rede |
| `Rndis.kt` | O RNDIS: os quadros Ethernet que entram e saem |
| `NetworkLink.kt` | O ARP e o IP entre `192.168.60.1`, o aparelho, e `192.168.60.2`, os óculos |

Só uma função abre o cabo, e a outra espera que ela o feche. O `PlugInActivity.kt` é a atividade que o Android chama quando os óculos entram
no cabo, e não tem tela: durante uma transmissão, ele só sai da frente, e fora dela abre a última função usada. Aberto assim, o
aplicativo já tem a permissão do USB.

### O Tinkerglass

| `tinkerglass/` | O que tem |
|---|---|
| `LinkPipe.kt`, `Framing.kt`, `Proto.kt` | Os quadros da ligação, os registros dos mods, e o pouco de Protocol Buffers que eles usam |
| `Link.kt` | A conversa com o Tinkerglass: a apresentação, abrir um mod nos óculos e um canal até ele |
| `PcDisplay.kt`, `DisplayStats.kt` | O VTX para o PC Display, e o que ele diz que mostrou |
| `ScreenCast.kt` | O LiveView do Screen Cast |

Foi escrito a partir da descrição dos protocolos, sem código do Tinkerglass, que é AGPL. O
[`windows/tinkerglass.h`](../windows/tinkerglass.h), o [`pcdisplay.h`](../windows/pcdisplay.h) e o
[`screencast.h`](../windows/screencast.h) os descrevem, para o aplicativo do Windows, que é igual no cabo.

### O LiveView

| `liveview/` | O que tem |
|---|---|
| `VideoSource.kt` | De que lado do cabo o vídeo vem |
| `GogglesUdp.kt`, `LiveProtocol.kt`, `LiveSession.kt` | O UDP, de `192.168.60.1:12346` a `192.168.60.2:9003`, e a sessão, até as unidades H.264 completas |
| `AndroidAccessoryPipe.kt`, `LogicLink.kt`, `Duml.kt`, `AccessorySession.kt` | O outro lado do cabo, com os óculos no comando do USB: o túnel, as mensagens, o registro e o vídeo |
| `H264.kt`, `StreamOpening.kt`, `Preroll.kt` | Os quadros do vídeo, e onde um decodificador pode começar num vídeo com um IDR só |
| `H264Codecs.kt`, `H264Player.kt` | Que decodificador usar, e a imagem ao vivo |
| `Recompressor.kt`, `Recording.kt` | O mesmo vídeo com um quadro inteiro por segundo, num MP4 da galeria |
| `ViewerSession.kt`, `ViewerStage.kt`, `ViewerActivity.kt`, `ViewerScreen.kt` | A conexão, até onde ela chegou, e a tela |

**A gravação comprime o vídeo de novo.** Os óculos mandam um quadro inteiro, um IDR, ao começar, e daí em diante refazem a imagem em
faixas. Um arquivo com o vídeo como veio seria correto, mas o único ponto em que um player pode entrar nele é o primeiro quadro, que
também seria a capa na galeria. Então um segundo decodificador leva os quadros direto ao codificador do aparelho, a uns 31 Mb/s em
1080p a 50 quadros/s, e a imagem ao vivo não passa por nada disso. Para começar uma gravação, ou a imagem na tela, no meio do vídeo, o
aplicativo guarda o IDR e os quadros mais recentes.

### O VTX

| `pcsim/` | O que tem |
|---|---|
| `TransmissionService.kt` | A transmissão, para qualquer dos dois destinos. Para o Visor, uma VPN local que dá o `192.168.60.1` ao aparelho: o TCP é o do próprio Android |
| `PcSim.kt`, `Transmitter.kt`, `TransmissionStats.kt` | O protocolo, compatível com o VisorSim do Visor, com os quadros num compasso fixo, e as medidas |
| `LiveScreen.kt`, `FramePainter.kt` | A captura da tela, reduzida e centrada em 1920 x 1080, desenhada a cada 1/60 s |
| `ScreenEncoder.kt`, `H264.kt` | O codificador do aparelho: 20 Mb/s constantes, sem quadros B, perfil High, BT.601 para o Visor e BT.709 para o Tinkerglass |
| `Touchpad.kt`, `FingerTracker.kt` | A tela preta, e o que os dedos fazem |
| `PcSimSettings.kt` | O destino e a cor do cursor |

- **A VPN** só leva o `192.168.60.2`, e só deste aplicativo: nenhum outro tráfego do aparelho passa por ela. Ela fica de pé numa queda,
  enquanto o cabo, o RNDIS e o TCP recomeçam. Um envio parado por 2 s conta como queda.
- **O compasso**: um quadro com mais de um período de atraso recomeça a contagem, e o atraso não vira rajada. Desenhar, codificar e mandar
  são da mesma thread: com o TCP preso, ela deixa de desenhar.
- **O H.264**: para o Visor, só o primeiro quadro de cada conexão é IDR, e os seguintes refazem a imagem aos poucos, uma vez por segundo.
  Para o Tinkerglass, há um IDR por segundo, como no Windows. O aplicativo põe o AUD em cada quadro e o SPS e o PPS no IDR, e tira o SEI
  e o enchimento.
- **O touchpad** é um serviço de acessibilidade, que não pede para ler a tela. Os toques do cursor vão para a tela virtual dos óculos, e de
  lá o Android os leva ao aplicativo: na tela do aparelho, a janela preta os receberia.
- **O serviço só fica ligado durante a transmissão**, e se desliga no fim dela. Com a permissão `WRITE_SECURE_SETTINGS`, o aplicativo se
  soma à lista dos serviços ligados do Android, e deixa nela os dos outros aplicativos.
- **Na captura da tela inteira, o Android manda a janela preta junto**, e um aplicativo comum não consegue tirá-la. Então a janela deixa
  passar 1/12 do que está embaixo, com o brilho no mínimo, e o `FramePainter.kt` multiplica de volta: sobram 21 tons de cada cor, e ele alisa as
  faixas. A constante `TONS`, no `Touchpad.kt`, troca um aparelho mais escuro por mais tons. Outros dois jeitos não deram certo, no Android
  16: uma camada de acessibilidade presa à tela, que a captura também leva, e a captura em ponto flutuante, que o Android compõe em 8 bits
  de todo modo.
- **Os quadros grandes vão como estão.** Quando a imagem muda muito, um quadro chegou a 562 KB nos testes, contra 42 KB de média, e dá um
  segundo ruim. Limitá-los custaria nitidez a cada troca de cena.

## Compilar

Você precisa do JDK 21 e do SDK do Android, com a plataforma 36 e as build-tools 36.0.0. O SDK Manager do Android Studio instala as
duas, e o `sdkmanager "platforms;android-36" "build-tools;36.0.0"` também. O Gradle se baixa sozinho. Ele acha o SDK pela variável
`ANDROID_HOME`, ou por um arquivo `local.properties` em `android/`, com uma linha como
`sdk.dir=C:/Users/voce/AppData/Local/Android/Sdk`.

    git clone https://github.com/vsserafim/goggles-utils
    cd goggles-utils/android
    ./gradlew testDebugUnitTest assembleDebug

No Windows, a última linha é `.\gradlew.bat testDebugUnitTest assembleDebug`. O APK é o
`build/outputs/apk/debug/goggles-utils-debug.apk`. No macOS, ainda não foi compilado.

- **Para instalar**, `adb install -r build/outputs/apk/debug/goggles-utils-debug.apk`.
- **O APK de debug** tem também os [óculos simulados](#testar-sem-os-óculos), e é assinado com a chave de debug do seu computador. O
  Android não instala um APK por cima de outro assinado com outra chave: desinstale o antigo antes. As gravações ficam.
- **A versão** é a do arquivo [`VERSION`](../VERSION), na raiz do repositório, a mesma do Windows.
- **A única biblioteca no APK** é a padrão do Kotlin, com as anotações de que ela depende. Os testes na JVM usam o JUnit.
- **As licenças** que o aplicativo mostra em **Licenças** são o `LICENSE` e o `THIRD_PARTY_NOTICES.md`, da raiz do repositório, e os
  textos da pasta [`licenses/`](licenses). A compilação os copia para o APK.
- **Os SHA-256** de todas as dependências da compilação estão no `gradle/verification-metadata.xml`. Se você mudar uma dependência, rode
  `./gradlew --write-verification-metadata sha256 testDebugUnitTest assembleDebug assembleRelease` com o `GRADLE_USER_HOME` numa pasta
  vazia, e confira a diferença: com o cache cheio, o Gradle deixa alguns de fora. O arquivo do `aapt2` é outro no Linux, no Windows e no
  macOS, e o Gradle só soma o do seu sistema. O script abaixo soma os três.

### Assinar com a sua chave

O APK de release sai sem assinatura. Crie uma chave uma vez, e guarde-a: só um APK assinado com ela atualiza o que você instalou. O
`zipalign` e o `apksigner` estão na pasta `build-tools/36.0.0` do SDK:

    keytool -genkeypair -keystore my.keystore -alias goggles -keyalg RSA -keysize 4096 -validity 10000
    ./gradlew assembleRelease
    zipalign -f -p 4 build/outputs/apk/release/goggles-utils-release-unsigned.apk aligned.apk
    apksigner sign --ks my.keystore --out goggles-utils.apk aligned.apk

### O script de quem mantém o projeto

O `build.sh` gera o vídeo da prova, e testa, compila e assina num contêiner do Docker, a partir do WSL. Não serve a todos: a imagem
do Docker e a chave de assinatura não estão no repositório, e o vídeo pede um ffmpeg do Windows com o `h264_nvenc`. Ele diz o que falta.

    bash android/build.sh                 # os testes e o APK assinado
    bash android/build.sh --tests         # só os testes
    bash android/build.sh --debug         # os testes e o APK de debug
    bash android/build.sh --verification  # os SHA-256 das dependências, para os três sistemas

Os APKs assinados por quem mantém o projeto têm o certificado com este SHA-256, que o `apksigner verify --print-certs` mostra:

    cc5832378814ba2e1ed89839ce2e737df61852325b96e3e8a8c3c9884ed64f4f

## Testar sem os óculos

Os comandos são da raiz do repositório, e pedem o `python` e o `adb` do SDK.

**No USB do próprio Android**, com qualquer APK: o `testing/usb_goggles/` faz os óculos dentro do kernel de um emulador, com o RNDIS, o
LiveView, o PC Sim e a ligação do Tinkerglass, e o aplicativo não sabe que são simulados. Sem os óculos de verdade, é o único jeito de
testar o código do USB, o encaixe e a troca entre as funções. Pede o Go, um ffmpeg no PATH com o x264, e um AVD com uma imagem
`google_apis`, que dá root, como a `system-images;android-37.0;google_apis;x86_64`. Ligue o emulador com `emulator -avd <nome>
-writable-system -no-snapshot`, instale o aplicativo nele e, no Git Bash:

    python testing/fake_liveview.py generate video.h264 --seconds 12
    bash testing/usb_goggles/emulator.sh prepare            # uma vez por AVD: liga o USB no Android dele, e o reinicia
    bash testing/usb_goggles/emulator.sh plug video.h264    # põe o cabo
    bash testing/usb_goggles/emulator.sh unplug             # tira o cabo

Esses óculos não têm o Tinkerglass. Para tê-lo, deixe o `testing/fake_tinkerglass.py` rodando no computador, e ponha o cabo com o
endereço dele, como o emulador o vê:

    python testing/fake_tinkerglass.py --liveview video.h264 --fps 30 --output received.h264 --seconds 600
    TINKERGLASS=10.0.2.2:9170 bash testing/usb_goggles/emulator.sh plug

Sem argumento, ele lista o resto: desligar o compartilhamento nos óculos, ver o registro deles e trazer o vídeo que o PC Sim recebeu.
Ele recusa um aparelho que não seja emulador. O USB dele leva um pacote por milissegundo, e não serve para medir o desempenho.

**Sem passar pelo USB**, só com o APK de debug. Estes comandos são para o PowerShell: o Git Bash muda o caminho `/sdcard`.

- **LiveView**: a `SimulatorActivity` é a mesma tela, com óculos simulados que mandam um arquivo H.264, como o `video.h264` acima. Com
  `--ez accessory true`, são eles que comandam o USB:

      adb push video.h264 /sdcard/Android/data/br.eti.serafim.gogglesutils/files/stream.h264
      adb shell am start -n br.eti.serafim.gogglesutils/.liveview.SimulatorActivity

- **PC Sim**: o `testing/fake_goggles.py` faz o papel dos óculos do RNDIS para baixo, com o TCP e o ARP do Linux, e o `testing/pcsimtx.py`
  como receptor. Roda como root, no WSL. Pará-lo e abri-lo de novo é tirar e pôr o cabo. O segundo
  comando vai em outro terminal:

      wsl -u root -- python3 testing/fake_goggles.py
      adb shell am start -n br.eti.serafim.gogglesutils/.pcsim.PcSimActivity --es fake_goggles 10.0.2.2:9160

- **Tinkerglass**: com o mesmo `fake_tinkerglass.py`, um comando para o LiveView e outro para o VTX. A opção `--fault` dele faz coisas
  erradas de propósito:

      adb shell am start -n br.eti.serafim.gogglesutils/.liveview.SimulatorActivity --es fake_tinkerglass 10.0.2.2:9170
      adb shell am start -n br.eti.serafim.gogglesutils/.pcsim.PcSimActivity --es fake_tinkerglass 10.0.2.2:9170

Os óculos simulados mostram que o aplicativo concorda com o que se sabe dos óculos, e não como os de verdade se comportam.

## O que já foi testado

### Este aplicativo, em óculos de verdade

Em 25 de dezembro de 2026, com o Tinkerglass, num tablet com o Android 17, o autor o usou e tudo funcionou. Nada foi medido, e não há
anotações de cada passo.

### Este aplicativo, no emulador

No Android 17, com os óculos simulados no USB. **Com o Tinkerglass**, em 25 de dezembro de 2026, com o APK de debug do código de agora:

- **VTX**: o vídeo da prova a 60 quadros/s, com todos os quadros mostrados e nenhum perdido, a tela, e o touchpad na tela inteira.
- **LiveView** a 30 quadros/s, com uma gravação, decodificada do começo ao fim.
- **O cabo** tirado e posto durante uma transmissão, que voltou sozinha, e a troca entre as duas funções, nos dois sentidos, em menos de
  um segundo.
- **O que pode dar errado**: o mod faltando, outra versão do protocolo, uma recusa, o mod fechado nos óculos, silêncio, queda, um mod
  que morre, uma pausa e imagem nenhuma. O aplicativo diz o motivo ou volta sozinho, e o LiveView segue com o da DJI quando o
  Tinkerglass não serve.

**Com a rede dos óculos**, com um APK assinado que não foi publicado, antes de a interface ser traduzida. O código do USB mudou depois
disso, e com o de agora só o LiveView, com uma gravação, e a tela mandada ao PC Sim foram vistos de novo:

- **LiveView** a 30 e a 50 quadros/s, sem unidade incompleta nem quadro perdido. Com o cabo tirado durante uma gravação, o arquivo é salvo,
  e, com ele de volta, o vídeo e a gravação voltam sozinhos, em outro arquivo. Os quatro MP4 foram decodificados do começo ao fim. Com o
  compartilhamento desligado, a tela diz o que fazer, e o vídeo volta quando ele é ligado. Com os óculos no comando do USB, só pela
  `SimulatorActivity`.
- **VTX para o PC Sim**: o vídeo da prova chegou igual, byte a byte. A tela, o touchpad na tela inteira, com um clique do cursor, e o touchpad num
  aplicativo só foram conferidos nos quadros que chegaram. Com o cabo tirado e posto, a transmissão volta sozinha, 5,6 e 6,7 s depois da
  queda, contado o tempo sem o cabo.
- **Uma tela de tablet**: o LiveView na vertical e na horizontal, com uma gravação, e o touchpad na tela inteira,
  com um clique no lugar certo.
- **Parar e recomeçar** a transmissão, seis vezes seguidas. **A troca** entre as funções, nos dois sentidos, em cerca de 1 s. **O encaixe**
  com cada função ativa, com o pedido da VPN na tela, com o aplicativo fechado e no primeiro uso.
- **As recusas**: captura negada, aparelho bloqueado e queda do aplicativo aparecem como aviso.
- **O serviço do touchpad** se liga com a transmissão e se desliga no fim dela, e deixa ligado o de outro aplicativo. Não fica ligado depois
  de uma queda, de uma atualização ou de uma parada forçada.

O emulador não diz nada do desempenho: nele, o VTX fica entre 12 e 60 quadros/s, conforme a imagem, e uma gravação a 50 quadros/s
perde mais de um terço deles, e avisa.

Os testes na JVM passam no código de agora. Um deles confere que as sete línguas têm os mesmos textos.

### Os aplicativos anteriores, em óculos de verdade, com um celular recente

- **LiveView**: 1920 x 1080 a 50 quadros/s, nenhum quadro perdido, 9 ms em média do cabo à tela. A gravação daquela versão não serviu. A
  de agora passou no codificador do mesmo celular, com o mesmo vídeo: todos os quadros, em ordem. Mas os óculos não
  estavam ligados.
- **VTX**: o vídeo da prova cumpriu o critério dos 10 minutos. A tela ao vivo ficou 10 min 11 s sem cair, com média de 59,72 quadros/s e
  15 segundos abaixo de 57 quadros, e uns 30 ms da tela ao H.264 pronto.
- **O touchpad**, com a captura de um aplicativo só, e o cursor.

### O que ainda falta, em óculos de verdade

- Os números: os quadros por segundo, o atraso, os quadros perdidos e quanto tempo fica sem cair.
- O LiveView da DJI e o VTX para o Visor, neste aplicativo: o código do USB foi refeito.
- Se o Tinkerglass precisa do OTG Wired Connection ligado.
- O que a gravação custa à imagem ao vivo, e uma longa o bastante para trocar de arquivo.
- O touchpad na tela inteira: quanto o aparelho escurece, e se ele mantém os 60 quadros/s.
- Se o OTG Wired Connection fica ligado com o cabo fora.
- Os óculos no comando do USB.
