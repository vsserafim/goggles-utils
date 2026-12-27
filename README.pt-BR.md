<div align="center">

<img src="docs/images/icon.png" width="96" alt="">

# Goggles Utils

[![Windows](https://github.com/vsserafim/goggles-utils/actions/workflows/windows.yml/badge.svg)](https://github.com/vsserafim/goggles-utils/actions/workflows/windows.yml) [![Android](https://github.com/vsserafim/goggles-utils/actions/workflows/android.yml/badge.svg)](https://github.com/vsserafim/goggles-utils/actions/workflows/android.yml) [![MIT](https://img.shields.io/badge/license-MIT-blue)](LICENSE)

[English](README.md) · **Português** · [Español](README.es.md) · [Français](README.fr.md) · [Italiano](README.it.md) · [Polski](README.pl.md) · [Deutsch](README.de.md)

</div>

O **Goggles Utils** é um aplicativo gratuito e de código aberto que liga os DJI Goggles 3 ao seu PC só com o cabo USB-C. Ele põe a tela do seu PC dentro dos óculos, mostra e grava no PC o que os óculos mostram e transforma as gravações do DVR analógico em vídeos com boa imagem. Funciona com o **Tinkerglass** e com o **Visor**, e o LiveView funciona também com o firmware original da DJI. No **Goggles N3**, o VTX também funciona, com o Tinkerglass e o [PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3), um mod do mesmo autor.

<p align="center"><img src="docs/images/vtx.png" width="820" alt="VTX"><br><sub>O VTX no Windows. As imagens desta página usam óculos simulados e um voo desenhado, com o aplicativo em inglês.</sub></p>

## Funcionalidades

### VTX: o seu PC dentro dos óculos

- **O que mandar:** uma tela inteira ou a janela de um programa, com uma prévia de como fica nos óculos.
- **Troca na hora:** escolha outra tela ou janela sem derrubar a transmissão.
- **Quadros por segundo:** 50, 60, 100 ou 120 FPS, em 1080p. No Goggles N3, 60 ou 120.
- **Taxa de bits:** de 10 a 50 Mb/s. O aplicativo sugere a certa para os quadros por segundo.
- **Ponteiro do mouse:** aparece nos óculos, ou não.
- **Barra de tarefas:** se você quiser, some sozinha enquanto uma tela inteira é transmitida.
- **Só o conteúdo da janela:** sem a barra de título e as bordas.
- **FPS e taxa nos óculos:** no canto da imagem, no tamanho e na cor que você escolher.
- **Sem distorção:** uma tela de qualquer tamanho cabe nos óculos sem esticar.
- **Números ao vivo:** com o Tinkerglass, os quadros que chegaram aos óculos, os perdidos e o atraso.
- **Desempenho máximo:** um perfil de energia da placa da NVIDIA, só para este aplicativo, que evita engasgos.
- **Destino:** no Goggles 3, Tinkerglass (PC Display) ou Visor (PC Sim). No Goggles N3, Tinkerglass (PC Sim N3).

### LiveView: os óculos no seu PC

- **Imagem completa:** tudo o que os óculos mostram, com o OSD, em 1080p.
- **Tela cheia:** com F11 ou dois cliques.
- **Gravação:** em MP4, exatamente como os óculos mandaram, sem recomprimir. Se o vídeo para e volta, a gravação continua no mesmo arquivo.
- **Fonte:** o Tinkerglass, sem nada para configurar, ou o firmware original da DJI, pela rede USB dos óculos.
- **Reconexão automática** se o vídeo parar.

### DVR: as gravações analógicas com boa imagem

- **Três imagens:** Melhorada, com menos ruído e mais nitidez; Melhorada com IA, com o dobro do tamanho; ou Original do Visor.
- **NTSC e PAL:** vídeo de altura inteira, sem entrelaçamento, a 59,94 ou 50 FPS.
- **Tamanho do arquivo:** pela qualidade, até sem perdas, pela taxa de bits ou por um tamanho máximo, de 10 a 500 MB.
- **Uma lista inteira de uma vez:** arraste os arquivos `VISR_…_UNPROCESSED.mp4` para a janela. Os originais nunca mudam.
- **Limite de consumo** da placa de vídeo, para a conversão não sobrecarregar um nobreak ou uma bateria portátil.

### O aplicativo

- **Tudo junto:** o LiveView, o VTX e o DVR funcionam ao mesmo tempo, numa janela só.
- **Na bandeja:** com a janela fechada, ele continua transmitindo e convertendo.
- **7 línguas:** português, inglês, espanhol, francês, italiano, polonês e alemão.
- **Linha de comando,** para scripts.
- **Sem conta, sem anúncio e sem telemetria.**
- **Android, experimental:** o LiveView e o VTX num celular ou tablet, sem root. A tela do aparelho pode ficar preta e servir de touchpad. Veja o [guia do Android](android/README.pt-BR.md).

### Mais imagens

| LiveView | DVR |
|---|---|
| <img src="docs/images/liveview.jpg" alt="LiveView"> | <img src="docs/images/dvr.png" alt="DVR"> |

<p align="center"><img src="docs/images/android-home.png" width="220" alt="Android"> <img src="docs/images/android-vtx.png" width="220" alt="VTX, Android"></p>

## Versões testadas

| Nos óculos | Versão | O que foi testado |
|---|---|---|
| Firmware da DJI, Goggles 3 | 01.00.1600 | O que o Tinkerglass aceita |
| **Tinkerglass** | 0.5.0-dev-965db8e0 | Tudo o que está nas três linhas seguintes, em 25 de dezembro de 2026, no Windows 10 |
| Screen Cast | 0.6.1 | LiveView em 1080p a 30 quadros/s por quase 7 minutos, sem perder nenhum quadro |
| PC Display | 0.7.0 | VTX em 1080p a 100 quadros/s: 7.744 quadros, nenhum perdido, 3,6 ms do envio à tela |
| Os dois ao mesmo tempo | – | Cerca de um minuto, sem perda |
| Fonte da DJI, sem a participação de nenhum mod | – | LiveView em 1080p a 30 quadros/s |
| **Visor**, PC Sim | Número não anotado, teste de 7 de dezembro de 2026 | VTX a 100 quadros/s, mas com o pcsim-vtx, o aplicativo que veio antes deste. O Goggles Utils em si só transmitiu a um PC Sim simulado |
| **Visor**, DVR analógico | – | Duas gravações NTSC inteiras convertidas |
| **Goggles N3**, PC Sim N3 | 0.1.2, no firmware 01.00.0900 da DJI | VTX em 1080p a 120 quadros/s, em 26 e 27 de dezembro de 2026: 74.461 quadros em 10 minutos, e os óculos não informaram nenhuma perda |

Os óculos são os do autor. No Windows 11, tudo passou com óculos simulados. O aplicativo do Android funcionou com o Tinkerglass nestes óculos, num tablet com o Android 17, mas nada foi medido. Se você experimentar algo que não está aqui, [conte como foi](https://github.com/vsserafim/goggles-utils/issues). O [guia do Windows](windows/README.pt-BR.md#resultados-medidos) tem todos os números.

## Você usa o Visor?

O Goggles Utils foi escrito primeiro para o Visor Mod, porque era o que eu usava. Depois migrei para o Tinkerglass, e por isso **não testo mais com o Visor**. O VTX para o PC Sim e a conversão do DVR continuam aqui, e não pretendo tirá-los, mas uma versão nova do Visor pode quebrá-los sem que eu perceba.

**Se você usa o Visor e quer ajudar a manter o Goggles Utils compatível com as próximas versões dele, a sua colaboração é muito bem-vinda.** Testar uma versão nova e contar o que aconteceu já ajuda muito. Para começar, [abra uma issue](https://github.com/vsserafim/goggles-utils/issues) ou leia o [CONTRIBUTING.md](CONTRIBUTING.md).

## Você tem uma placa da AMD ou da Intel?

O VTX agora também pode usá-las, mas isso é **experimental e precisa de quem teste**. Eu não tenho placa da AMD nem da Intel. Só pude testar o mesmo caminho com o codificador que o driver da NVIDIA oferece ao Windows, mandando para óculos simulados, e ali ele foi tão bem quanto o de sempre. Numa placa da AMD ou da Intel, e em óculos de verdade, ninguém experimentou ainda.

**Se você tem uma dessas placas, experimente o VTX e [abra uma issue](https://github.com/vsserafim/goggles-utils/issues) contando como foi**, mesmo que tudo tenha funcionado. Diga qual é a placa, o driver e os óculos, a quantos quadros por segundo, e se a imagem ficou fluida, com as cores certas e sem atraso. Em **Diagnóstico**, o **Copiar o registro** traz o codificador e os tempos dele: leia antes de publicar, porque as issues são públicas. Teste no chão, nunca durante o voo.

Não há nada para escolher: o aplicativo vê qual é a placa. O LiveView funciona com qualquer uma, e o DVR também, menos na qualidade sem perdas.

## Antes de usar

O Goggles Utils é um projeto independente e não oficial. Não é feito, aprovado nem endossado pela DJI.

- **Nunca use o VTX voando.** Ele troca a imagem do voo nos óculos pela sua tela. É para o chão, com um simulador, por exemplo.
- **Não voe pela janela do LiveView.** Ela é para quem assiste e para gravar, e pode atrasar, travar ou cair. A tela do piloto
  são os óculos.
- Ligue o cabo e deixe tudo pronto antes de decolar. Voar com óculos não dispensa o contato visual com o drone: siga as regras
  do lugar onde você voa.
- **O uso é por sua conta e risco**, em óculos que sejam seus. O Goggles Utils não instala nada neles. O Tinkerglass e o Visor,
  que algumas funções pedem, modificam os óculos: isso pode anular a garantia, e os [termos da DJI](https://www.dji.com/terms)
  podem permitir que ela tome medidas contra a sua conta. O programa vem sem garantia nenhuma.

## O que é preciso

Um cabo USB-C que passe dados, e:

| Função | Nos óculos | No PC |
|---|---|---|
| LiveView | O [Tinkerglass](https://tinkerglass.org) com o mod **Screen Cast**, ou nada além do firmware da própria DJI | Windows 10 2004 ou mais novo, de 64 bits |
| VTX | O Tinkerglass com o mod **PC Display**, ou o Visor com o **PC Sim**. No Goggles N3, o Tinkerglass com o mod **[PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3)** | Windows 10 2004 ou mais novo, de 64 bits, e uma placa da NVIDIA como a principal, com o driver 570 ou mais novo. As placas da AMD e da Intel são [experimentais](#você-tem-uma-placa-da-amd-ou-da-intel) |
| DVR | Nada: ele trabalha com os arquivos do cartão de memória | Windows 10 2004 ou mais novo, de 64 bits. As imagens melhoradas usam a placa de vídeo |

O Tinkerglass tem de ser o **0.5.0 ou mais novo**, com o Screen Cast 0.5.0 e o PC Display 0.6.0 ou mais novos. Em 25 de dezembro de
2026, o site dele ainda instala o 0.4.0, que não funciona com o Goggles Utils, e o 0.5.0 só existe em versões de desenvolvimento,
como a do [dev.tinkerglass.org](https://dev.tinkerglass.org) e a da
[linha de comando](https://github.com/tinkerglass-org/tinkerglass#quick-start) dele. O LiveView da DJI e o VTX para o Visor não
precisam do Tinkerglass.

No **Goggles N3**, só o VTX foi testado, a partir do Windows, com o PC Sim N3 0.1.2. O LiveView da DJI não funciona nele: o menu
desses óculos não tem a opção de que ele precisa.

O aplicativo do Android pede o Android 10 ou mais novo, sem root.

## Instalar no Windows

1. Baixe o `goggles-utils-<versão>.exe` da página de
   [Releases](https://github.com/vsserafim/goggles-utils/releases) e abra. Ele não pede administrador.
2. O instalador ainda não tem assinatura digital, então o Windows pode mostrar "O Windows protegeu o computador". Confira se o
   arquivo veio da página de Releases e se o SHA-256 dele é o do `SHA256SUMS.txt` (`Get-FileHash <arquivo>`, no PowerShell), e
   então escolha **Mais informações** e **Executar assim mesmo**. Com o Controle Inteligente de Aplicativos ligado, o Windows 11
   pode bloqueá-lo, e não tem como permitir um aplicativo só.

O aplicativo abre na língua do Windows. A caixa do canto superior direito troca a língua.

O aplicativo do Android é o `goggles-utils-<versão>.apk`, na mesma página. O [guia do Android](android/README.pt-BR.md#instalar) diz
como instalar.

Este programa usa código do [FFmpeg](https://ffmpeg.org), sob a licença
[LGPLv2.1 ou posterior](windows/ffmpeg/COPYING.LGPLv2.1), como um programa à parte. O código-fonte do FFmpeg vai em cada Release.

## Primeiros passos

**Com o Tinkerglass no Goggles 3**, ligue os óculos no cabo e espere eles terminarem de iniciar. No Windows, clique em **Conectar**, no
LiveView, ou em **Transmitir**, no VTX. No Android, ative **OTG Wired Connection** nos óculos, em Settings > About, e abra o
**LiveView** ou o **VTX**. O Screen Cast e o PC Display abrem sozinhos, e não há rede para configurar.

**Com o Goggles N3**, para o VTX no Windows:

1. Instale o mod [PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3), ligue o cabo e espere os óculos terminarem de iniciar.
2. Nos óculos, na linha **tinkerglass** do menu, abra **Mods > PC Sim N3 > Open**.
3. No VTX, escolha o destino **Goggles N3: Tinkerglass (PC Sim)**. Na primeira vez, clique em **Configurar a rede** e aceite o
   pedido de administrador. Então clique em **Transmitir**. O botão Voltar dos óculos fecha o PC Sim N3.

**Sem o Tinkerglass**, no Goggles 3:

1. Ligue o cabo e, nos óculos, ative **OTG Wired Connection**, em Settings > About (em português, Conexão com fio OTG ao
   computador, em Configurações > Sobre).
2. No Windows, na primeira vez, clique em **Configurar a rede** e aceite o pedido de administrador.
3. Para o LiveView, nos óculos, empurre o botão 5D para trás e ative **Share Liveview to Mobile Device via Wi-Fi**: o vídeo vem
   pelo cabo, mas só com ele ativado. Sem drone vinculado, ative também **Camera View Recording**, em Settings > Camera >
   Advanced Camera Settings. Então, no Windows, escolha a fonte **DJI (rede USB)** e clique em **Conectar**. No Android, abra o
   **LiveView**.
4. Para o VTX, abra **More > PC Sim** nos óculos, com o VisorSim fechado no PC. Então, no Windows, escolha o destino
   **Goggles 3: Visor (PC Sim)** e clique em **Transmitir**. No Android, abra o **VTX** e troque o **Destino** para
   **Visor (PC Sim)**.

**Para o DVR**, arraste os arquivos do cartão de memória para a janela e clique em **Converter**. Os originais não mudam.

O resto está nos guias: **[Windows](windows/README.pt-BR.md)** e **[Android](android/README.pt-BR.md)**.

## Privacidade

Não há conta, anúncio nem telemetria, e ele não procura atualizações. O Goggles Utils só fala com os óculos, pelo USB, a não ser
que você digite outro endereço, para testes. As gravações, os ajustes e o registro do diagnóstico ficam no seu aparelho até você
compartilhá-los. No Android, a VPN é local e só leva o tráfego entre o aplicativo e os óculos, e o serviço de acessibilidade do
touchpad não consegue ler a tela.

## Ajudar

Relatos, traduções e código são bem-vindos, em português ou em inglês: veja o [CONTRIBUTING.md](CONTRIBUTING.md). O que mudou em
cada versão está no [CHANGELOG.md](CHANGELOG.md), e os problemas de segurança vão pelo [SECURITY.md](SECURITY.md). Os três estão
em inglês.

| Pasta | O que tem |
|---|---|
| `windows/` | O aplicativo e a linha de comando, em C++, com o script de compilação, o instalador e as traduções |
| `android/` | O aplicativo, em Kotlin |
| `testing/` | Óculos simulados, para testar sem os de verdade, em Python e Go, e um gerador de gravações do DVR |
| `docs/` | As imagens destas páginas |

No código, os comentários estão em inglês. Muitos nomes ainda estão em português, a língua do autor.

## De onde veio

O LiveView começou como uma cópia modificada do [knpuma/goggle-3-liveview](https://github.com/knpuma/goggle-3-liveview), de
quando ele estava sob a licença MIT. O VTX começou como um aplicativo separado, o pcsim-vtx, do autor deste. A conversão do DVR é
o [Visor-Mods/dvr-decoder](https://github.com/Visor-Mods/dvr-decoder) reescrito em C++, e as imagens Melhorada e Melhorada
com IA foram acrescentadas aqui. Obrigado aos autores deles, ao projeto [Tinkerglass](https://github.com/tinkerglass-org), que documenta os seus protocolos, e ao
[third-eye](https://github.com/wllm-rbnt/third-eye).

## Licença

[MIT](LICENSE). O que é de terceiros, com as licenças, está no [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md), em inglês, que
também fala das patentes de codecs.

Este trabalho não foi autorizado, patrocinado nem aprovado de nenhuma forma pela DJI, e não tem vínculo com a DJI, o Visor, o
projeto Tinkerglass ou a NVIDIA, nem o endosso deles. DJI e os nomes dos produtos da DJI são marcas da SZ DJI Technology Co., Ltd.
NVIDIA é marca comercial e/ou registrada da NVIDIA Corporation nos EUA e em outros países. Todos os outros nomes são dos seus donos, e só aparecem para
dizer com o que este programa funciona.
