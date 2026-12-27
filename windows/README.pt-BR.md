# Goggles Utils para Windows

[English](README.md) · **Português**

Uma janela para os DJI Goggles 3 e o seu PC. O VTX também transmite ao Goggles N3:

| | O que faz |
|---|---|
| **LiveView** | Mostra e grava no PC o que os óculos mostram |
| **VTX** | Manda aos óculos uma tela do PC ou a janela de um programa |
| **DVR** | Converte as gravações analógicas do mod Visor em vídeos comuns. Não precisa dos óculos |

O LiveView e o VTX usam o cabo USB e podem funcionar ao mesmo tempo. O instalador traz dois programas: o `goggles-utils.exe`, o
aplicativo, e o `goggles-utils-cli.exe`, a linha de comando, para scripts e medições.

**Testado em óculos de verdade:** o LiveView do Tinkerglass e o da DJI, o VTX para o Tinkerglass, no Goggles 3 e no Goggles N3, e
o LiveView e o VTX juntos pelo Tinkerglass. **Ainda não:** o VTX para o Visor funcionou em óculos de verdade num aplicativo
anterior, separado, mas neste só rodou contra óculos simulados. O DVR converteu duas gravações de um Visor de verdade. Os números
e as condições de cada um estão em [Resultados medidos](#resultados-medidos).

## Requisitos

- Windows 10 versão 2004 (build 19041) ou mais novo, de 64 bits (x64).
- Para o LiveView, os DJI Goggles 3. Para o VTX, o Goggles 3 ou o Goggles N3. Nenhum outro modelo de óculos foi testado.
- Um cabo USB-C que leve dados.

O que cada função pede:

| Função | No PC | Nos óculos |
|---|---|---|
| LiveView do Tinkerglass | Mais nada | O [Tinkerglass](https://tinkerglass.org) com o mod **Screen Cast** |
| LiveView da DJI | A [rede USB dos óculos](#a-rede-usb-dos-óculos) configurada | Nada a instalar, mas [três ajustes](#liveview) a ativar |
| VTX para o Tinkerglass, Goggles 3 | Uma placa da NVIDIA, com driver 570 ou mais novo, que seja a primeira placa de vídeo do PC: veja os [Limites](#limites). As placas da AMD e da Intel são [experimentais](#placas-da-amd-e-da-intel) | O Tinkerglass com o mod **PC Display** |
| VTX para o Tinkerglass, Goggles N3 | A mesma placa, e a rede USB dos óculos configurada | O Tinkerglass com o mod **[PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3)** aberto |
| VTX para o Visor, Goggles 3 | A mesma placa, e a rede USB dos óculos configurada | O mod Visor, com **More > PC Sim** aberto |
| DVR | Para as imagens melhoradas, uma placa de vídeo, de qualquer marca | Nada: bastam os arquivos `VISR_…_UNPROCESSED.mp4` |

Dessas funções, só o VTX depende da marca da placa.

O LiveView da DJI não funciona no Goggles N3, porque o menu desses óculos não tem a opção de que ele precisa. O LiveView do
Tinkerglass não foi testado neles. O PC Sim N3 foi testado na versão 0.1.2.

No Goggles 3, o Tinkerglass tem de ser o 0.5.0 ou mais novo, com o Screen Cast 0.5.0 e o PC Display 0.6.0 ou mais novos: o 0.4.0
fala um protocolo mais antigo, e o aplicativo diz isso ao conectar. Em 25 de dezembro de 2026, o site do Tinkerglass ainda instala
o 0.4.0, e o 0.5.0 só existe em versões de desenvolvimento, como a do [dev.tinkerglass.org](https://dev.tinkerglass.org) e a da
[linha de comando](https://github.com/tinkerglass-org/tinkerglass#quick-start) dele.

## Instalar

Baixe o `goggles-utils-<versão>.exe` dos [Releases](https://github.com/vsserafim/goggles-utils/releases) e abra-o. Ele
instala só para o seu usuário, sem pedir administrador, em `%LOCALAPPDATA%\Programs\Goggles Utils`, com um atalho no menu Iniciar
e, se você quiser, outro na área de trabalho. O instalador não tem assinatura digital, e o Windows pode avisar sobre isso: os
detalhes, e como conferir o arquivo, estão no [README da raiz](../README.pt-BR.md#instalar-no-windows).

Instalar por cima de uma versão antiga, ou desinstalar, fecha antes o aplicativo, se ele estiver aberto. Uma gravação do LiveView
em andamento é salva. A desinstalação, nas Configurações do Windows > Aplicativos, remove umas coisas e mantém outras:

| Removido | Mantido |
|---|---|
| Os programas e os atalhos | As gravações e os vídeos convertidos |
| Os ajustes, em `HKCU\Software\Goggles Utils` | O endereço da rede USB dos óculos. Para tirá-lo, desfaça a rede no aplicativo antes de desinstalar |
| Os registros, em `%LOCALAPPDATA%\Goggles Utils` | |
| O perfil de energia do Goggles Utils no driver da NVIDIA | |

Para instalar por um script, sem as telas do instalador: `goggles-utils-<versão>.exe /VERYSILENT /SUPPRESSMSGBOXES`.

## A janela

As quatro áreas ficam em cima: **LiveView**, **VTX**, **DVR** e **Diagnóstico**, também com Ctrl+1 a Ctrl+4. A aba de cada uma
diz o que está em andamento nela, como "LiveView · gravando" ou "VTX · transmitindo". Trocar de área não interrompe nada.

No rodapé de todas fica o estado da rede USB dos óculos, que só o LiveView da DJI e o VTX para o PC Sim, no
Visor ou no Goggles N3, usam:

| Cor | O que quer dizer |
|---|---|
| Verde | Pronta |
| Amarelo | Falta configurar, ou o Windows ainda confere o endereço, ou os óculos estão no USB e o Windows não ativou a rede deles |
| Vermelho | Conflito: outro adaptador, ou outro aparelho no cabo, já usa um dos dois endereços, ou alguém fixou outro endereço no adaptador dos óculos, e nele o aplicativo não mexe |
| Cinza | Os óculos não estão no USB |

O botão ao lado é o **Configurar a rede** ou o **Desfazer a rede**. Os dois pedem permissão pelo Windows (UAC). Dá para configurar
com o LiveView ou o VTX já esperando os óculos. Para desfazer, antes desconecte o LiveView da DJI e pare o VTX para o PC Sim.

**Fechar a janela** na área do VTX, ou em qualquer uma enquanto o VTX transmite ou o DVR converte, leva o aplicativo para a bandeja
do Windows, ao lado do relógio, e tudo continua. Clique no ícone para abrir a janela de novo, ou com o botão direito para **Abrir o
Goggles Utils**, **Transmitir** ou **Parar a transmissão**, e **Sair**. Nos outros casos, fechar a janela fecha o aplicativo.

Os ajustes, a área e o lugar da janela ficam guardados para a próxima vez. Só um aplicativo roda de cada vez: abrir de novo traz o
que está aberto para a frente.

### LiveView

O LiveView é para assistir e gravar. Não pilote por ele: a imagem demora mais a chegar ao PC, e pode parar.

Antes de conectar, a área mostra como preparar os óculos, conforme a **Fonte**. As duas dão o mesmo vídeo H.264 que os óculos fazem
para o aplicativo do celular, com o OSD.

- **Tinkerglass (Screen Cast)**, a de fábrica. Ligue os óculos no USB e clique em **Conectar**: o Screen Cast abre sozinho neles, e
  fecha quando você desconecta. Se alguém o fechar nos óculos, o LiveView se desconecta.
- **DJI (rede USB)**. Nos óculos:
  1. Em Settings > About, ative **OTG Wired Connection** (em português, Conexão com fio OTG ao computador, em Configurações >
     Sobre).
  2. Empurre o botão 5D para trás e ative **Share Liveview to Mobile Device via Wi-Fi**. O vídeo vem pelo cabo, mas só com ele
     ativado.
  3. Para ver a tela sem o drone, ative **Camera View Recording**, em Settings > Camera > Advanced Camera Settings.

  Se a rede estiver pronta e os óculos não responderem, tire o cabo e ponha de novo.

Depois:

- **Conectar** espera o que faltar, o cabo, a rede ou o vídeo, e diz o que é. Com a DJI, se só falta a rede, o aplicativo a pede ao
  Windows uma vez. Se o vídeo para, o aplicativo o pede de novo, até ele voltar ou você desconectar.
- **Gravar** salva o vídeo num MP4 do jeito que os óculos o mandaram, sem recomprimir, em `Vídeos\Goggles Utils`. Se o vídeo para e
  volta, a gravação segue no mesmo arquivo. Se o aplicativo cair, o que já foi gravado continua abrindo.
- **Tela cheia (F11)**: o botão, F11 ou dois cliques na imagem. Esc volta.
- Enquanto há vídeo, a tela do PC não se apaga.

### VTX

> **Nunca use o VTX em voo.** Ele troca a imagem do voo pela tela do seu PC.

Escolha uma tela ou uma janela na lista, confira a prévia do quadro de 1920 × 1080 e clique em **Transmitir**. Dois cliques na lista
fazem o mesmo. Durante a transmissão, escolher outra linha troca o que vai aos óculos sem derrubar a conexão.

| Opção | De fábrica | O que faz |
|---|---|---|
| **Destino** | Goggles 3: Tinkerglass (PC Display) | A quais óculos mandar, e a qual mod. Com o **Goggles 3: Tinkerglass (PC Display)**, o PC Display abre sozinho nos óculos, e sair dele por lá encerra a transmissão. Com o **Goggles N3: Tinkerglass (PC Sim)**, abra Mods > PC Sim N3 > Open nos óculos, na linha tinkerglass do menu, e configure a rede. Com o **Goggles 3: Visor (PC Sim)**, abra More > PC Sim nos óculos, configure a rede e pare o VisorSim, o programa do próprio Visor para o PC, se ele estiver rodando |
| **Quadros por segundo** | 100, ou 120 no Goggles N3 | 50, 60, 100 ou 120. No Goggles N3, 60 ou 120 |
| **Taxa de vídeo (Mb/s)** | 24, ou 30 no Goggles N3 | De 10 a 50 |
| **Só o conteúdo da janela, sem a moldura** | Ligado | Manda o interior da janela, sem a barra de título e as bordas |
| **Mostrar o ponteiro do mouse nos óculos** | Ligado | Por cima da tela ou da janela, no lugar e no tamanho dele |
| **Mostrar os quadros/s e a taxa nos óculos** | Desligado | "100 fps" e "24 Mbps" no canto de cima à esquerda, com o **Tamanho** e a **Cor** que você escolher |
| **Ocultar a barra de tarefas com uma tela inteira** | Ligado | Só enquanto a fonte é uma tela. A barra volta quando você para, troca para uma janela ou sai. Se o aplicativo cair, ela volta na próxima vez que ele abrir |
| **Placa de vídeo no desempenho máximo** | Como estiver no driver | Grava no driver da NVIDIA um perfil de energia, só para o Goggles Utils, que evita [trancos](#vtx-1) |

O destino, os quadros por segundo, a taxa e o perfil de energia só mudam com a transmissão parada. O resto pode mudar durante ela.

#### Placas da AMD e da Intel

**Isto é experimental**: ainda não rodou numa placa da AMD ou da Intel, nem em óculos de verdade. Se você experimentar, [conte como
foi](https://github.com/vsserafim/goggles-utils/issues), mesmo que tenha funcionado, com o registro de **Diagnóstico > Copiar o
registro**.

Não há nada para escolher. Se a placa de vídeo 0 for da NVIDIA, o VTX usa o NVENC, como sempre. Se não for, ou se o NVENC não abrir,
ele usa o codificador H.264 que o driver da placa oferece ao Windows, e o rodapé diz que é experimental. O driver tem de ser o do
fabricante: o básico do Windows não traz codificador. Nas edições N do Windows, é preciso instalar o Media Feature Pack, nos
recursos opcionais.

O VTX recusa um codificador que mostraria a imagem com atraso, por reter mais de quatro quadros ou por mudar a ordem deles, e diz
isso.

Para experimentar este caminho numa placa da NVIDIA, abra o aplicativo com `--encoder windows`.

**O encaixe.** A fonte vai sempre inteira, e nunca esticada. Se couber em 1920 × 1080, vai pixel a pixel, no centro, com preto em
volta. Se for maior, é reduzida até caber. Nunca é ampliada.

**Os quadros por segundo e a taxa andam juntos.** Mudar um ajusta o outro, por esta tabela:

| Quadros por segundo | 50 | 60 | 100 | 120 |
|---|---|---|---|---|
| Taxa indicada | 12 Mb/s | 16 Mb/s | 24 Mb/s | 30 Mb/s |

- **Se você muda os quadros por segundo**, a taxa passa a ser a indicada para eles. Uma taxa maior que você mesmo tenha escolhido
  continua.
- **Se você muda a taxa**, os quadros por segundo passam ao maior número para o qual ela basta, até 100. Para mandar com uma taxa
  menor sem perder quadros por segundo, escolha primeiro os quadros, e depois a taxa.
- **Os 120** só são usados se você escolher, porque a taxa de atualização da tela dos óculos não foi medida. Eles continuam enquanto
  a taxa basta para eles.
- **No Goggles N3** é o contrário: 120 é o padrão, e uma taxa de 30 Mb/s ou mais leva aos 120. O aplicativo guarda os quadros por
  segundo e a taxa desses óculos à parte dos do Goggles 3.

**O estado**, embaixo, fica verde transmitindo, amarelo procurando os óculos e vermelho com erro. Abaixo dele vão as medidas,
atualizadas a cada segundo. A "imagem nova" é quantas imagens novas por segundo a tela ou a janela deu. Com o Tinkerglass, aparece
também o que os óculos dizem: os quadros que chegaram à tela, quanto demoraram e quantos se perderam. O PC Sim N3 também diz
quantos quadros recebeu e entregou à tela, e o "Scanout" fica em "--", porque esse ele não manda. Se os óculos saírem do USB, o aplicativo
espera a volta deles.

### DVR

O Visor grava o vídeo analógico como ele chega, um campo por imagem, com metade da altura, em arquivos como o
`VISR_0001_UNPROCESSED.mp4`. A conversão junta os campos e tira o entrelaçamento. Sai um MP4 em H.264, com a data da gravação:

| | Melhorada e Original do Visor | Melhorada com IA |
|---|---|---|
| NTSC, 59,94 quadros/s | 640 × 480 | 1280 × 960 |
| PAL, 50 quadros/s | 640 × 576 | 1280 × 1152 |

Arraste as gravações para a janela, ou use **Adicionar gravações…**, e clique em **Converter**. Elas são convertidas uma de cada vez,
e as originais não mudam. Os vídeos vão para `Vídeos\Goggles Utils`, ou para a **Pasta de saída** que você escolher, e nunca
substituem outro arquivo: `VISR_0001.mp4`, depois `VISR_0001 (2).mp4`. Dois cliques numa linha pronta abrem o vídeo dela. Adicionar
uma gravação que já está na lista a põe de novo na fila, para tentar outras opções.

| Opção | Escolhas |
|---|---|
| **Imagem** | **Melhorada**, a de fábrica: completa cada quadro com os campos vizinhos, seguindo o movimento, tira ruído, e dá nitidez e contraste. **Melhorada com IA**: a mesma, com o dobro do tamanho, por uma rede neural. Demora umas quatro vezes mais, e pede uma boa placa de vídeo. **Original do Visor**: só junta os campos e tira o entrelaçamento, como o conversor do Visor |
| **Qualidade** | Sem perdas, Alta (a de fábrica), Equilibrada, Média ou Menor. A Sem perdas pede uma placa da NVIDIA, e poucos programas abrem o arquivo |
| **Taxa de vídeo** | De 1 a 20 Mb/s, no lugar da qualidade |
| **Tamanho máximo** | De 10 a 500 MB. O vídeo fica na qualidade escolhida se couber, e senão na maior taxa que cabe |
| **Consumo** | O máximo que a placa da NVIDIA pode consumir na conversão, 250 W de fábrica, para o PC não sobrecarregar um nobreak ou uma bateria portátil. Veja [as medições](#o-consumo-do-dvr) |

Se a placa de vídeo não fizer a imagem escolhida, o aplicativo faz a mais próxima que ela conseguir, e avisa. **Parar** apaga o vídeo
que não terminou. Uma gravação sem as marcas dos campos do Visor também é convertida, mas a ordem dos campos é um palpite, e a linha
dela avisa.

### Diagnóstico

O registro do que aconteceu em cada função e na rede, com a hora. **Copiar o registro** e **Abrir a pasta** são para quando você
pedir ajuda, e **Licenças** abre a pasta com as licenças do aplicativo e do que ele usa.

O registro fica em `%LOCALAPPDATA%\Goggles Utils\diagnostics.txt`, e o da abertura anterior, ao lado, em `diagnostics-previous.txt`.
Ele tem as versões do aplicativo e do Windows, o estado da rede, o nome do programa que o VTX manda, os caminhos das gravações e as
medidas de cada função. Os títulos das janelas não vão para ele, e a sua pasta pessoal aparece como `%USERPROFILE%`. Mesmo assim,
leia antes de publicar. O registro sai na língua da janela: para tê-lo em inglês, abra o aplicativo com `--lang en`.

## A língua

O aplicativo e a linha de comando estão em inglês, português do Brasil, espanhol, francês, italiano, polonês e alemão. Eles usam,
nesta ordem:

1. a língua do `--lang`, só daquela vez: `goggles-utils.exe --lang de`;
2. a escolhida na lista do canto de cima à direita da janela;
3. a primeira das línguas de exibição do Windows que o aplicativo tenha;
4. o inglês.

Trocar a língua na janela fecha o aplicativo e o abre de novo, e por isso a lista só funciona com tudo parado. As gravações que
esperam na lista do DVR continuam lá. Numa janela estreita, a lista das línguas some, para dar lugar às abas.

**Para corrigir ou completar uma tradução**, edite o arquivo `.po` da língua, em [`translations/`](translations), com o
[Poedit](https://poedit.net) ou qualquer editor de texto. O que faltar aparece em inglês. Depois, com o PowerShell 7:

    pwsh windows/translations.ps1            # confere cada .po contra o código, e lista o que falta
    pwsh windows/translations.ps1 -Update    # põe os textos novos do código, em branco, e tira os que saíram

Os marcadores, como `%s` e `%d`, têm de ser os mesmos do texto em inglês. Se a ordem mudar, numere-os: `%2$s … %1$s`. Os nomes dos
menus dos óculos ficam em inglês.

**Para acrescentar uma língua**, ponha uma linha em `$linguas`, no começo do `translations.ps1`, rode-o com `-Update` e traduza o `.po`
novo. Se a regra do plural não for uma das que existem, ela vai no `language.h`. O instalador tem os textos dele, em `[Languages]` e
`[CustomMessages]` do `installer.iss`.

## Linha de comando

Os comandos e as opções são em inglês. Os antigos, em português, ainda valem.

O instalador não põe os programas no PATH. Para usar os comandos abaixo, abra o PowerShell na pasta dos programas, e ponha `.\` antes
do nome:

    cd "$env:LOCALAPPDATA\Programs\Goggles Utils"
    .\goggles-utils-cli.exe list

### O aplicativo

    goggles-utils.exe --source window:Liftoff --transmit
    goggles-utils.exe --source screen:0
    goggles-utils.exe --stop
    goggles-utils.exe --connect

| Opção | O que faz |
|---|---|
| `--source screen:N` | Escolhe uma tela. O N começa em 0, como o `goggles-utils-cli list` as numera. A janela a mostra como "Tela N+1" |
| `--source window:TEXTO` | Escolhe a janela que tem o texto no título |
| `--source program:NOME.exe` | Escolhe a janela do programa |
| `--target tinkerglass`, `tinkerglass-n3` ou `visor` | Para onde o VTX manda: Goggles 3 com o Tinkerglass, Goggles N3 com o Tinkerglass, ou Goggles 3 com o Visor |
| `--encoder nvidia` ou `windows` | Faz o VTX usar o NVENC ou o [codificador do Windows](#placas-da-amd-e-da-intel), até o aplicativo ser fechado. Sem ele, o aplicativo escolhe pela placa |
| `--transmit`, `--stop` | Começa e encerra o VTX |
| `--liveview-source tinkerglass` ou `dji` | De onde vem o LiveView |
| `--connect` | Conecta o LiveView |
| `--lang XX` | A língua desta vez: `en`, `pt-BR`, `es`, `fr`, `it`, `pl` ou `de` |

Se o aplicativo já estiver aberto, uma segunda chamada repassa as opções a ele, menos o `--lang`. A fonte muda até durante a
transmissão. O destino, o codificador e a fonte do LiveView só mudam parados.

### goggles-utils-cli

| Comando | O que faz |
|---|---|
| `list` | As telas da placa de vídeo 0 e as janelas abertas |
| `liveview [opções]` | Recebe o LiveView, até o Ctrl+C |
| `send [opções]` | O VTX: manda uma tela ou uma janela, até o Ctrl+C |
| `dvr GRAVAÇÃO [SAÍDA] [opções]` | Converte uma gravação. Sem SAÍDA, o vídeo vai ao lado dela |
| `network [setup\|undo]` | Configura ou desfaz a rede USB dos óculos. Sem nada depois, diz como ela está |
| `power [on\|off]` | Liga ou desliga o perfil de energia no driver da NVIDIA. Sem nada depois, diz como ele está |
| `--selftest` | Confere o próprio programa, sem óculos nem placa da NVIDIA |
| `--version`, `--help` | A versão, e todas as opções de cada comando |

Alguns exemplos:

    goggles-utils-cli liveview --record voo.mp4
    goggles-utils-cli liveview --source dji --seconds 60 --output voo.h264
    goggles-utils-cli send                                     # monitor 0, 100 quadros/s, 24 Mb/s, ao Tinkerglass
    goggles-utils-cli send --window Liftoff --fps 60
    goggles-utils-cli send --target tinkerglass-n3             # ao Goggles N3, 120 quadros/s, 30 Mb/s
    goggles-utils-cli send --target visor --pattern            # uma barra que anda, para ver a fluidez nos óculos
    goggles-utils-cli send --monitor 0 --seconds 30 --log tempos.csv --output enviado.h264
    goggles-utils-cli dvr VISR_0001_UNPROCESSED.mp4
    goggles-utils-cli dvr VISR_0001_UNPROCESSED.mp4 voo.mp4 --image ai --max-size 10
    goggles-utils-cli dvr VISR_0001_UNPROCESSED.mp4 --marks    # só diz o que o arquivo tem

O `send` tenta de novo a cada segundo se os óculos não estiverem prontos, e se reconecta sozinho. Os óculos atendem um transmissor
de cada vez, então pare o VTX no aplicativo antes de usá-lo. O código de saída é 2 para uma opção errada, 1 para uma falha e 0 para
o resto. O `liveview` só dá 0 se veio vídeo e os arquivos estão inteiros, e o `dvr`, se o vídeo está inteiro. O `send` parado pelo
Ctrl+C ou pelo `--seconds` dá 0 mesmo que os óculos nunca tenham respondido.

## Testar sem os óculos

Os scripts da pasta [`testing/`](../testing) fazem o papel dos óculos, pela rede do próprio PC. Os que estão abaixo pedem o Python 3.10
ou mais novo. Para gerar ou comparar vídeos, precisam também de um ffmpeg no PATH com o x264 e o x265, como o do
`winget install Gyan.FFmpeg`.

[Compile](#compilar) antes. Os comandos são para o PowerShell, da raiz do repositório. Em cada teste, inicie o script num terminal e
o aplicativo em outro.

**Saia do aplicativo antes de cada teste**, até do instalado: feche a janela e, se ele for para a bandeja, clique no ícone com o
botão direito e escolha **Sair**. Se houver um aberto, as opções vão para ele, e ele ignora um novo destino enquanto
transmite, e uma nova fonte do LiveView enquanto está conectado.

O VTX usa a placa de vídeo aqui também. Ele manda a tela principal, ou a última fonte que você escolheu.

    # Um vídeo para o LiveView, do primeiro e do último teste
    python testing/fake_liveview.py generate video.h264 --seconds 12 --fps 30

    # O Tinkerglass, com o PC Display e o Screen Cast ao mesmo tempo. O script espera o aplicativo por 30 segundos
    python testing/fake_tinkerglass.py --port 9170 --output chegou.h264 --liveview video.h264 --fps 30 --seconds 30
    windows/build/goggles-utils.exe --target tinkerglass@127.0.0.1:9170 --transmit --liveview-source tinkerglass@127.0.0.1:9170 --connect

    # O PC Sim, como Visor. Para o do Goggles N3, use tinkerglass-n3. O script termina quando o aplicativo para de transmitir
    python testing/pcsimtx.py receiver --port 19153 --output chegou.h264
    windows/build/goggles-utils.exe --target visor@127.0.0.1:19153 --transmit

    # O LiveView da DJI
    python testing/fake_liveview.py send video.h264 --port 19003 --fps 30
    windows/build/goggles-utils.exe --liveview-source dji@127.0.0.1:19003 --connect

Quando terminar, apague os arquivos `.h264`: o `chegou.h264` tem a sua tela. O aplicativo fica com o último
destino, então escolha de novo o seu.

A linha de comando aceita os mesmos endereços, no `send --target` e no `liveview --source`. O `fake_tinkerglass.py` atende um
programa de cada vez: só o aplicativo faz as duas coisas juntas, na mesma conexão. Os scripts também falham de propósito: o
`fake_tinkerglass.py --fault` cai do USB, recusa o vídeo ou se cala, e o `fake_liveview.py send` perde, repete e embaralha
pedaços. O cabeçalho de cada arquivo lista os casos.

Para o DVR, o `fake_dvr.py` gera cinco gravações, em NTSC e em PAL, com as falhas do sinal analógico, e compara dois vídeos quadro a
quadro. Na comparação abaixo, o `original.mp4` é o vídeo sem perdas que você faz da mesma gravação com o
[dvr-decoder](https://github.com/Visor-Mods/dvr-decoder) original. O nosso pede uma placa da NVIDIA, porque também é sem perdas. Os
dois só são iguais em todos os quadros se usarem a mesma versão do ffmpeg: [os resultados](#dvr-2) dizem o que muda.

    python testing/fake_dvr.py generate recordings
    windows/build/goggles-utils-cli.exe dvr recordings/VISR_0002_UNPROCESSED.mp4 nosso.mp4 --image original --quality 0
    python testing/fake_dvr.py compare nosso.mp4 original.mp4

E estes não pedem óculos, nem ffmpeg no PATH, nem placa da NVIDIA:

    windows/build/goggles-utils-cli.exe --selftest
    python testing/pcsimtx.py --selftest
    python testing/fake_liveview.py --selftest

Os óculos simulados mostram que o aplicativo concorda com o que se sabe de cada protocolo, e não como os óculos de verdade se
comportam.

## Compilar

Você precisa do PowerShell 7, das Ferramentas de Build do Visual Studio 2022 com C++ e o SDK do Windows e, só para o instalador, do
Inno Setup 6. Não precisa de uma placa da NVIDIA para compilar nem para rodar o autoteste. Estes comandos instalam tudo isso, e o
Git. Não foram testados numa máquina limpa:

    winget install Git.Git
    winget install Microsoft.PowerShell
    winget install JRSoftware.InnoSetup
    winget install Microsoft.VisualStudio.2022.BuildTools --override "--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --add Microsoft.VisualStudio.Component.VC.Tools.x86.x64 --add Microsoft.VisualStudio.Component.Windows11SDK.26100"

A Microsoft licencia as Ferramentas de Build como um complemento do Visual Studio. O Visual Studio Community é gratuito para pessoas
físicas e para projetos de código aberto. Depois, num terminal novo:

    git clone https://github.com/vsserafim/goggles-utils
    cd goggles-utils
    pwsh windows/build.ps1                 # ou, sem o instalador: pwsh windows/build.ps1 -NoInstaller

Tudo sai em `windows/build/`: os dois programas, com `ffmpeg/`, `ai/` e `licenses/` ao lado, e o instalador. O script termina com o
SHA-256 de cada um. A versão está no arquivo [`VERSION`](../VERSION), o mesmo do Android.

- **Versões em uso**: Ferramentas de Build 17.14, MSVC 14.44 e SDK do Windows 10.0.26100.
- **Sem outras dependências.** O código é C++17 e Win32, com o runtime do C++ dentro dos programas (`/MT`). As bibliotecas da NVIDIA
  são as do driver, carregadas durante a execução.
- **Programas reproduzíveis.** Os dois programas saem iguais, byte a byte, em qualquer pasta e de uma compilação para outra, com as
  mesmas versões do MSVC e do SDK do Windows. É por isso que o script usa `/Brepro` e que o código não tem namespaces anônimos, cujo
  nome interno o MSVC tira do caminho do arquivo. O instalador não é reproduzível, porque o Inno Setup grava a data nele.
- **O `ffmpeg.exe` não é compilado aqui.** Ele está em [`ffmpeg/`](ffmpeg), com o [script](ffmpeg/build-windows-decoder-linux.sh)
  que o compila num contêiner do Linux.

Os comentários do código são em inglês, e muitos nomes ainda são em português. Estes são os arquivos principais:

| Arquivo | O que tem |
|---|---|
| `window.cpp`, `theme.cpp`, `page_*.cpp` | O aplicativo: a janela, as cores e os controles, e cada área |
| `cli.cpp` | A linha de comando e o autoteste |
| `liveview.h`, `video_view.h` | O LiveView: o protocolo da DJI, a gravação, e a imagem na janela |
| `vtx.h`, `nvenc/` | O VTX: captura, encaixe, ponteiro, NVENC, relógio e perfil de energia |
| `encoder.h`, `encoder_mf.h`, `h264.h` | O que os codificadores do VTX têm em comum, o do Windows, e os cabeçalhos do H.264 |
| `tinkerglass.h`, `screencast.h`, `pcdisplay.h` | A conexão USB com o Tinkerglass, e os dois mods dele |
| `output.h`, `visor.h` | O que os destinos do VTX têm em comum, e o PC Sim, no Visor e no Goggles N3 |
| `usb_network.h` | A rede USB dos óculos |
| `dvr_recording.h`, `dvr.h` | O DVR: a leitura da gravação e das marcas, e a conversão |
| `dvr_gpu.h`, `dvr_ai.h`, os `.hlsl` deles e `ai/` | A imagem melhorada, a rede neural e os pesos dela |
| `dvr_power.h` | O limite de consumo da conversão |
| `ffmpeg_process.h` | O `ffmpeg.exe` como um processo à parte |
| `language.h`, `translations.ps1`, `translations/`, `text.h` | As traduções e as funções de texto |
| `build.ps1`, `installer.iss` | A compilação e o instalador |

## Como funciona

### LiveView

- **Do Tinkerglass**, o aplicativo pede que o Screen Cast seja aberto nos óculos e ganha um canal até ele, pelo USB. Cada registro
  do canal traz um pedaço inteiro do vídeo, já na ordem. Se ele se cala por 5 segundos, o aplicativo o abre de novo. Se o Screen
  Cast se recusa a começar, ou se alguém o fecha nos óculos, o aplicativo não insiste.
- **Da DJI**, o aplicativo cumprimenta os óculos por UDP, de `192.168.60.1:12346` para `192.168.60.2:9003`, e eles mandam o H.264 em
  pedaços pequenos, cada um com um cabeçalho de 20 bytes. O aplicativo os junta em unidades, normalmente de uma imagem cada, aceita
  pedaços fora de ordem e repetidos, confirma cada unidade quando chega o último pedaço dela, e descarta as que ficam incompletas.
- **Decodificar e gravar** são dois processos do `ffmpeg.exe`. Um devolve as imagens, e o outro só põe o H.264 num MP4. Se a tela não
  acompanha, o aplicativo descarta imagens, e a gravação segue inteira.

### VTX

- **A captura de uma tela** usa o Desktop Duplication. Se a tela não mudou, a última imagem se repete. Se a duplicação cai, numa
  troca de modo ou com um jogo em tela cheia exclusiva, o aplicativo a refaz.
- **A captura de uma janela** usa o Windows.Graphics.Capture, que funciona mesmo com outras janelas por cima e segue o tamanho dela.
  Uma janela minimizada repete a última imagem, e uma fechada vira preto. O Windows pode desenhar uma borda amarela em volta da
  janela capturada. Ela só aparece no PC, e não nos óculos.
- **O ponteiro e as medidas** são desenhados numa cópia do quadro, pelo Direct2D. Numa tela, o ponteiro vem separado da imagem, e
  passa pelo mesmo encaixe. Uma aproximação: nos ponteiros que misturam uma cor com a tela embaixo, essa cor vira uma simples
  inversão.
- **A codificação** vai direto ao NVENC, ajustado para latência ultrabaixa: preset P1, taxa constante com um buffer de um quadro,
  uma imagem inteira por segundo e nenhum quadro B. É compatível com o VisorSim, e as taxas indicadas, 0,24 Mb por quadro,
  arredondadas para a opção seguinte, seguem a proporção que o VisorSim usa a 100 quadros/s. As cores vão em BT.601 ao PC Sim e em
  BT.709 ao PC Display.
- **Sem o NVENC**, a codificação passa pelo Media Foundation, até o codificador que o driver da placa oferece, com os mesmos ajustes
  onde ele os aceita. Antes, o processador de vídeo da placa converte o quadro para NV12. Cada quadro é então posto no formato dos
  que o NVENC faz, que se sabe que funciona nos óculos: os parâmetros antes de cada imagem inteira, com a mesma descrição das cores
  e do tempo, e nada além das fatias. Antes de conectar, alguns quadros mostram quantos o codificador retém, e os ajustes que ele
  recusou vão para o registro.
- **O relógio** segue o monitor quando a taxa de atualização dele é múltipla dos quadros por segundo, e um temporizador de alta
  resolução quando não é, ou quando a fonte é uma janela. Cada quadro sai no começo do período seguinte, para que o tempo de
  codificar não vire tranco nos óculos. Isso custa um período de latência, 10 ms a 100 quadros/s.
- **O perfil de energia** existe porque, com pouco a fazer, o driver desacelera a placa, e codificar passa de cerca de 1,3 ms para
  entre 4 e 20 ms por quadro, o que aparece como tranco. O perfil põe o "Power management mode" em "Prefer maximum performance", a
  mesma opção do painel de controle da NVIDIA, só para os dois programas do Goggles Utils.
- **Para o Tinkerglass, no Goggles 3**, o vídeo vai pelo USB, sem a rede. Os óculos com o Tinkerglass têm duas interfaces USB
  iguais, e cada uma atende um programa só. O aplicativo pega a última que estiver livre e deixa a primeira para a página do
  Tinkerglass no navegador, que pode ficar aberta. O VTX e o LiveView dividem a conexão do aplicativo. Se o USB não dá conta, no
  máximo quatro quadros esperam, e os seguintes são descartados até uma imagem inteira.
- **Para o Visor**, o vídeo vai por TCP, à porta 9153 dos óculos. O cabeçalho do [`testing/pcsimtx.py`](../testing/pcsimtx.py)
  descreve o protocolo. O aplicativo também pede o diagnóstico que o VisorSim mostra, e o exibe se os óculos o mandarem. Nos
  testes, o Visor não mandou.
- **Para o Goggles N3**, o protocolo é o mesmo, e quem responde é o mod PC Sim N3 do Tinkerglass. Ele manda o diagnóstico. A
  especificação da DJI diz que a tela desses óculos é de 60 Hz, e 50 e 100 não casam com 60, por isso o aplicativo não os oferece.
  Os 120 servem para baixar o atraso, porque cada imagem é mais nova quando a tela a pega.

### A rede USB dos óculos

O LiveView da DJI e o VTX para o PC Sim, no Visor ou no Goggles N3, usam uma rede que os óculos criam no cabo USB. Eles ficam em
`192.168.60.2` e não distribuem endereços, então o PC precisa de um fixo: `192.168.60.1/30`, sem gateway. O `/30` manda só quatro
endereços pelo cabo. O VisorSim usa `/24`, que também alcança os óculos, mas toma a faixa `192.168.60.x` inteira. O aplicativo
mostra essa como uma rede a configurar.

O aplicativo acha o adaptador pelo dispositivo USB (`USB\VID_2CA3&PID_0020`), e não pelo nome. O único programa que roda como
administrador é o `netsh`, do Windows, com o comando que a janela de permissão mostra:

    netsh interface ipv4 set address name=<índice> source=static address=192.168.60.1 mask=255.255.255.252 gateway=none
    netsh interface ipv4 set address name=<índice> source=dhcp

O primeiro configura a rede, e o segundo a desfaz. DNS, gateway e firewall não mudam. O endereço fica no adaptador quando você tira
os óculos. Em outra porta USB, o Windows pode criar outro adaptador, que também precisa ser configurado.

### DVR

- **A leitura.** O Visor põe em cada imagem uma marca, que diz se ela é um campo de cima ou de baixo, o número dele, e se é uma
  repetição, uma imagem preta ou o aviso do começo. O aplicativo lê as marcas do MP4 e planeja o que vai em cada período, para que os
  de cima e os de baixo sempre se alternem: o campo como veio, deslocado meia linha, inserido onde faltou um, ou preto. As regras são
  as do [dvr-decoder](https://github.com/Visor-Mods/dvr-decoder), reescritas em C++.
- **A Original do Visor** junta os campos dois a dois, e o ffmpeg tira o entrelaçamento com o `bwdif`.
- **A Melhorada** roda na placa de vídeo, em Direct3D 11. As linhas que faltam e a média que tira o ruído vêm dos 10 campos em volta
  de cada um, levados para onde as coisas estão naquele instante. O ruído é medido em cada região e faixa de brilho, e por isso a
  limpeza é forte à noite e leve de dia. A textura que a média apagou, e que não era ruído, é devolvida.
- **A Melhorada com IA** passa a imagem limpa pela rede `realesr-general-x4v3` do
  [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN), com o DirectML do Windows. Ao começar, ela confere a própria conta na
  placa, e passa a um modo mais lento e mais exato se for necessário.
- **A codificação** usa o NVENC e, sem ele, o codificador H.264 do Windows. As quatro qualidades com perdas foram escolhidas por
  medição, para ficar perto dos CRF 16, 20, 24 e 28 da ferramenta original, que usa o x264.
- **O arquivo** tem `.partial` no fim do nome até ficar completo, e é apagado se a conversão falha ou para.
- **O limite de consumo** lê quanto a placa da NVIDIA consome e desacelera a conversão para caber no limite. Também limita cada um
  dos dois processos do `ffmpeg.exe` a um oitavo do processador.

## Resultados medidos

Os tempos são de um PC com uma placa da NVIDIA das mais fortes. Com outra placa, eles mudam.

### Em óculos de verdade

Os testes com o Tinkerglass usaram a versão 0.5.0-dev-965db8e0, com o Screen Cast 0.6.1 e o PC Display 0.7.0, em óculos com o
firmware 01.00.1600.

| Teste | Resultado |
|---|---|
| LiveView, do Tinkerglass e da DJI | 1920 × 1080 a 30 imagens por segundo nos dois |
| LiveView do Tinkerglass por quase 7 minutos | 11.982 imagens, nenhuma perdida |
| VTX para o Tinkerglass, uma tela Full HD a 100 quadros/s, até 50 Mb/s | 7.744 quadros em duas transmissões, nenhum perdido. Decodificar levou 2,7 ms, e do envio à tela dos óculos passaram 3,6 ms, com 95 % em até 5 ms |
| LiveView e VTX juntos, pelo Tinkerglass | O LiveView seguiu em 30 imagens por segundo, sem perdas, e o VTX em 100 quadros/s, com 4 a 6 ms do envio à tela |
| Parar o VTX no PC, e sair do PC Display nos óculos | Os dois funcionam |
| VTX para o Goggles N3, um simulador a 120 quadros/s, por 6 minutos a 30 Mb/s e 4 minutos a 50 Mb/s | 74.461 quadros. Os óculos informaram cerca de 120 recebidos e entregues à tela por segundo, e nenhuma perda |
| VTX para o Goggles N3 a 60 quadros/s, até 50 Mb/s, por 11 minutos | 39.443 quadros, e os óculos não informaram nenhuma perda |

Os tempos do VTX começam quando o quadro sai do PC. Não incluem a captura, a codificação e o período do relógio. A documentação do
Screen Cast fala em cerca de 45 imagens por segundo sem o drone e 50 com ele, o que não foi visto aqui.

O Goggles N3 estava com o firmware 01.00.0900. O teste a 120 quadros/s foi feito com a versão 0.4.0 e o PC Sim N3 0.1.2. O de 60 foi
feito com a versão 0.2.0, que não tinha um destino para esses óculos: ela transmitia como se fosse ao Visor, com o mesmo
protocolo. Os números são os que os óculos contam, e não provam que cada quadro foi visto. O atraso não foi medido neles. Para o
autor, 120 ficou melhor do que 60 para voar num simulador.

A versão do VTX que veio antes deste aplicativo, o pcsim-vtx 0.5.0, mandou uma tela inteira ao PC Sim de óculos de verdade a 100
quadros/s, com o ponteiro e as medidas.

### Só com óculos simulados

- O VTX para o Visor neste aplicativo.
- O VTX pelo codificador do Windows, e só com o do driver da NVIDIA. Com um padrão de teste, a 100 quadros/s para o Tinkerglass e a
  120 quadros/s para o PC Sim, nenhum quadro se perdeu, e codificar levou de 1,5 a 1,6 ms em média, como direto no NVENC. Com o
  mesmo vídeo, a qualidade também foi a mesma, com até 0,3 dB de diferença. Placas da AMD e da Intel não foram testadas.
- Gravar o que vem do Screen Cast.
- Tirar o cabo no meio de uma transmissão para o Tinkerglass.
- O LiveView a 60 imagens por segundo, gravando, junto com o VTX a 100 quadros/s.
- A integridade do LiveView: o que o `--output` salva é igual, byte a byte, ao vídeo mandado, mesmo com pedaços trocados e repetidos
  e com o vídeo parando, e o MP4 tem todos os quadros que chegaram.
- A conexão com o Tinkerglass também foi conferida contra os programas dele, compilados para o Linux e alcançados por TCP:
  `tinkerglass_link` 0.5.0, `screencast_bridge` 0.5.0 e `pcdisplay_bridge` 0.7.0.

Desenhar o ponteiro leva cerca de 0,2 ms por quadro, e o ponteiro com as medidas, cerca de 0,3 ms.

### DVR

- **Gravações de verdade**: duas, de um Visor em NTSC, de 7 min 49 s e 6 min 36 s. As contagens das marcas são as mesmas da
  ferramenta original, e meio minuto da imagem Original do Visor, sem perdas, é idêntico ao que ela faz.
- **Gravações geradas**: com o mesmo ffmpeg, o 8.1, todos os quadros são idênticos aos da ferramenta original, em NTSC e em PAL, com
  repetições, imagens pretas, saltos e sem marcas. Com o 8.1.3 do instalador, mudam umas poucas linhas do primeiro e do último
  quadros, porque o próprio `bwdif` mudou.
- **Robustez**: 400 gravações estragadas de propósito não derrubaram a leitura, conferida com o AddressSanitizer.
- **Outras placas de vídeo**: as imagens melhoradas ainda não rodaram numa placa que não seja da NVIDIA. No Direct3D por software do
  Windows, dão o mesmo resultado.

| Imagem | Um minuto de gravação leva | A gravação de 6 min 36 s, na Alta |
|---|---|---|
| Original do Visor | De 4 a 8 s | 817 MB |
| Melhorada | Cerca de 14 s | 794 MB |
| Melhorada com IA | Cerca de 1 minuto | Cerca do dobro disso |

Esses tempos são sem limite de consumo. O de fábrica, de 250 W, dobra o da Melhorada com IA.

### O consumo do DVR

Medido na placa, na Melhorada com IA, sem perdas: com o limite em 150, 200, 250 e 300 W, ela consumiu 149, 199, 245 e 300 W em média.
O resto do PC soma a isso. Sem limite, uma placa das mais fortes pode puxar muito mais, o bastante para um nobreak ou uma bateria
portátil cortar a energia.

A 250 W, a conversão com IA leva o dobro do tempo da sem limite. O consumo sobe até o limite em uns 10 s, e pode passar dele em até
5 % por um instante. O limite vale para a média de um segundo, e não para os picos de milissegundos. Ele cobre só a conversão: um
jogo aberto ao mesmo tempo soma a ela. Se a placa não diz quanto consome, como as de outras marcas, a conversão anda a 60 campos por
segundo, perto da velocidade do próprio vídeo. A Original do Visor quase não usa a placa, e nela só vale o limite do processador.

## Limites

- **O VTX** só usa a placa de vídeo 0 do PC, a que o `goggles-utils-cli list` mostra. As telas ligadas a outra placa não aparecem na
  lista. Num notebook com duas placas, a 0 costuma ser a do processador, da Intel ou da AMD, e o VTX usa o [codificador
  experimental](#placas-da-amd-e-da-intel) mesmo que a outra seja da NVIDIA.
- **O VTX de uma janela** precisa dela inteira na tela. O Windows não desenha a parte que passa da borda da tela, e ali os óculos
  podem mostrar restos de outras janelas.
- **O VTX para o Tinkerglass** só manda H.264 em 2D: sem H.265, 3D nem movimento da cabeça.
- **O Screen Cast** só dá o LiveView pelo USB. A imagem da câmera sem o OSD e o modo dele pelo Wi-Fi não são usados.
- **Um vídeo de 60 quadros/s mandado a 100** nunca casa quadro a quadro. O que casa com 100 é conteúdo de 25, 50 ou 100 quadros/s,
  como um jogo limitado a 100.
- **DVR**: nenhuma gravação em PAL de um Visor de verdade foi convertida ainda, só as geradas. Os outros modos da ferramenta
  original e a saída dela em HEVC não estão aqui.

## Código de terceiros

O [`THIRD_PARTY_NOTICES.md`](../THIRD_PARTY_NOTICES.md), em inglês, tem os autores, as licenças e onde cada coisa está. Em resumo:

- O LiveView deriva do [Goggle 3 LiveView](https://github.com/knpuma/goggle-3-liveview), como ele era sob a licença MIT.
- A leitura e o plano do DVR são o [dvr-decoder](https://github.com/Visor-Mods/dvr-decoder) reescrito, MIT.
- Os pesos da rede neural são do [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN), BSD de 3 cláusulas, convertidos pelo
  [`ai/export.py`](ai/export.py).
- A busca do movimento da imagem melhorada segue equações e parâmetros do [OpenCV](https://opencv.org), BSD de 3 cláusulas.
- O `ffmpeg.exe` é o [FFmpeg](https://ffmpeg.org) 8.1.3, LGPL 2.1 ou posterior, um programa à parte que você pode substituir.
- O [`nvenc/nvEncodeAPI.h`](nvenc/nvEncodeAPI.h) e as estruturas do NVAPI no `vtx.h` são da NVIDIA, MIT.
- Os protocolos do Tinkerglass e do Visor foram implementados aqui, sem código desses projetos.
