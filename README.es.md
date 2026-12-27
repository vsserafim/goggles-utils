<div align="center">

<img src="docs/images/icon.png" width="96" alt="">

# Goggles Utils

[![Windows](https://github.com/vsserafim/goggles-utils/actions/workflows/windows.yml/badge.svg)](https://github.com/vsserafim/goggles-utils/actions/workflows/windows.yml) [![Android](https://github.com/vsserafim/goggles-utils/actions/workflows/android.yml/badge.svg)](https://github.com/vsserafim/goggles-utils/actions/workflows/android.yml) [![MIT](https://img.shields.io/badge/license-MIT-blue)](LICENSE)

[English](README.md) · [Português](README.pt-BR.md) · **Español** · [Français](README.fr.md) · [Italiano](README.it.md) · [Polski](README.pl.md) · [Deutsch](README.de.md)

</div>

**Goggles Utils** es una aplicación gratuita y de código abierto que conecta las DJI Goggles 3 a tu PC solo con el cable USB-C. Pone la pantalla de tu PC dentro de las gafas, muestra y graba en el PC lo que muestran las gafas y convierte las grabaciones del DVR analógico en vídeos con buena imagen. Funciona con **Tinkerglass** y con **Visor**, y LiveView también funciona con el firmware original de DJI. En las **Goggles N3**, VTX también funciona, con Tinkerglass y [PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3), un mod del mismo autor.

<p align="center"><img src="docs/images/vtx.png" width="820" alt="VTX"><br><sub>VTX en Windows. Las imágenes de esta página usan unas gafas simuladas y un vuelo dibujado, con la aplicación en inglés.</sub></p>

## Funciones

### VTX: tu PC dentro de las gafas

- **Qué enviar:** una pantalla entera o la ventana de un programa, con una vista previa de cómo se ve en las gafas.
- **Cambio al instante:** elige otra pantalla o ventana sin cortar la transmisión.
- **Fotogramas por segundo:** 50, 60, 100 o 120 fps, en 1080p. En las Goggles N3, 60 o 120.
- **Tasa de bits:** de 10 a 50 Mb/s. La aplicación sugiere la adecuada para los fps.
- **Puntero del ratón:** se ve en las gafas, o no.
- **Barra de tareas:** si quieres, se oculta sola mientras se envía una pantalla entera.
- **Solo el contenido de la ventana:** sin la barra de título ni los bordes.
- **Fps y tasa de bits en las gafas:** en la esquina de la imagen, con el tamaño y el color que elijas.
- **Sin distorsión:** una pantalla de cualquier tamaño cabe en las gafas sin estirarse.
- **Datos en vivo:** con Tinkerglass, los fotogramas que llegaron a las gafas, los perdidos y el retraso.
- **Máximo rendimiento:** un perfil de energía de la tarjeta NVIDIA, solo para esta aplicación, que evita tirones.
- **Destino:** en las Goggles 3, Tinkerglass (PC Display) o Visor (PC Sim). En las Goggles N3, Tinkerglass (PC Sim N3).

### LiveView: las gafas en tu PC

- **Imagen completa:** todo lo que muestran las gafas, con el OSD, en 1080p.
- **Pantalla completa:** con F11 o doble clic.
- **Grabación:** en MP4, exactamente lo que enviaron las gafas, sin recomprimir. Si el vídeo se detiene y vuelve, la grabación sigue en el mismo archivo.
- **Fuente:** Tinkerglass, sin nada que configurar, o el firmware original de DJI, por la red USB de las gafas.
- **Reconexión automática** si el vídeo se detiene.

### DVR: las grabaciones analógicas con buena imagen

- **Tres imágenes:** Mejorada, con menos ruido y más nitidez; Mejorada con IA, al doble de tamaño; u Original de Visor.
- **NTSC y PAL:** vídeo de altura completa, sin entrelazado, a 59,94 o 50 fps.
- **Tamaño del archivo:** por calidad, hasta sin pérdida, por tasa de bits o por un tamaño máximo, de 10 a 500 MB.
- **Una lista entera de una vez:** arrastra los archivos `VISR_…_UNPROCESSED.mp4` a la ventana. Los originales nunca cambian.
- **Límite de consumo** de la tarjeta gráfica, para que la conversión no sobrecargue un SAI o una batería portátil.

### La aplicación

- **Todo a la vez:** LiveView, VTX y DVR funcionan al mismo tiempo, en una sola ventana.
- **En la bandeja:** con la ventana cerrada, sigue transmitiendo y convirtiendo.
- **7 idiomas:** español, inglés, portugués, francés, italiano, polaco y alemán.
- **Línea de comandos,** para scripts.
- **Sin cuentas, sin anuncios y sin telemetría.**
- **Android, experimental:** LiveView y VTX en un teléfono o una tableta, sin root. La pantalla del dispositivo puede quedarse en negro y servir de panel táctil. Consulta la [guía de Android](android/README.md), en inglés.

### Más imágenes

| LiveView | DVR |
|---|---|
| <img src="docs/images/liveview.jpg" alt="LiveView"> | <img src="docs/images/dvr.png" alt="DVR"> |

<p align="center"><img src="docs/images/android-home.png" width="220" alt="Android"> <img src="docs/images/android-vtx.png" width="220" alt="VTX, Android"></p>

## Versiones probadas

| En las gafas | Versión | Qué se probó |
|---|---|---|
| Firmware de DJI, Goggles 3 | 01.00.1600 | El que admite Tinkerglass |
| **Tinkerglass** | 0.5.0-dev-965db8e0 | Todo lo de las tres líneas siguientes, el 25 de diciembre de 2026, en Windows 10 |
| Screen Cast | 0.6.1 | LiveView en 1080p a 30 fps durante casi 7 minutos, sin perder ningún fotograma |
| PC Display | 0.7.0 | VTX en 1080p a 100 fps: 7744 fotogramas, ninguno perdido, 3,6 ms desde el envío hasta la pantalla |
| Los dos a la vez | – | Alrededor de un minuto, sin pérdidas |
| Fuente DJI, sin que intervenga ningún mod | – | LiveView en 1080p a 30 fps |
| **Visor**, PC Sim | Número no anotado, prueba del 7 de diciembre de 2026 | VTX a 100 fps, pero con pcsim-vtx, la aplicación anterior a esta. Goggles Utils solo ha transmitido a un PC Sim simulado |
| **Visor**, DVR analógico | – | Dos grabaciones NTSC enteras convertidas |
| **Goggles N3**, PC Sim N3 | 0.1.2, con el firmware 01.00.0900 de DJI | VTX en 1080p a 120 fps, el 26 y el 27 de diciembre de 2026: 74 461 fotogramas en 10 minutos, y las gafas no informaron de ninguna pérdida |

Las gafas son las del autor. En Windows 11, todo funcionó con gafas simuladas. La aplicación de Android funcionó con Tinkerglass en estas gafas, en una tableta con Android 17, pero no se midió nada. Si pruebas algo que no está aquí, [cuéntanos cómo te fue](https://github.com/vsserafim/goggles-utils/issues). La [guía de Windows](windows/README.md#measured-results), en inglés, tiene todos los números.

## ¿Usas Visor?

Goggles Utils se escribió primero para el mod Visor, porque era el que yo usaba. Después me pasé a Tinkerglass, así que **ya no hago pruebas con Visor**. VTX hacia PC Sim y la conversión del DVR siguen aquí, y no pienso quitarlos, pero una versión nueva de Visor puede romperlos sin que yo me entere.

**Si usas Visor y quieres ayudar a que Goggles Utils siga siendo compatible con sus próximas versiones, tu colaboración es muy bienvenida.** Probar una versión nueva y contar qué pasó ya ayuda mucho. Para empezar, [abre una issue](https://github.com/vsserafim/goggles-utils/issues) o lee [CONTRIBUTING.md](CONTRIBUTING.md), en inglés.

## ¿Tienes una tarjeta AMD o Intel?

VTX ahora también puede usarlas, pero es **experimental y necesita gente que lo pruebe**. No tengo ninguna tarjeta AMD ni Intel. Solo pude probar el mismo camino con el codificador que el controlador de NVIDIA ofrece a Windows, enviando a gafas simuladas, y ahí funcionó tan bien como el de siempre. En una tarjeta AMD o Intel, y en gafas reales, nadie lo ha probado todavía.

**Si tienes una de estas tarjetas, prueba VTX y [abre una issue](https://github.com/vsserafim/goggles-utils/issues) contando cómo te fue**, aunque todo haya funcionado. Di qué tarjeta, controlador y gafas usaste, a cuántos fotogramas por segundo, y si la imagen se veía fluida, con los colores correctos y sin retraso. En **Diagnóstico**, **Copiar registro** incluye el codificador y sus tiempos: léelo antes de publicarlo, porque las issues son públicas. Pruébalo en tierra, nunca durante el vuelo.

No hay nada que elegir: la aplicación ve qué tarjeta es. LiveView funciona con cualquiera, y el DVR también, salvo en la calidad sin pérdidas.

## Antes de usarlo

Goggles Utils es un proyecto independiente y no oficial. No está hecho, aprobado ni respaldado por DJI.

- **Nunca uses VTX mientras vuelas.** Sustituye la imagen del vuelo en las gafas por tu pantalla. Es para usarlo en tierra,
  con un simulador, por ejemplo.
- **No vueles mirando la ventana de LiveView.** Es para los espectadores y para grabar, y puede ir con retraso, congelarse o
  cortarse. La pantalla del piloto son las gafas.
- Conecta el cable y deja todo listo antes de despegar. Volar con gafas no sustituye el contacto visual directo con el dron:
  sigue las normas del lugar donde vuelas.
- **Úsalo por tu cuenta y riesgo**, en gafas que sean tuyas. Goggles Utils no instala nada en ellas. Tinkerglass y Visor,
  necesarios para algunas funciones, sí las modifican: eso puede anular la garantía, y los
  [términos de DJI](https://www.dji.com/terms) pueden permitir que DJI tome medidas contra tu cuenta. El software se ofrece
  sin ninguna garantía.

## Qué necesitas

Un cable USB-C de datos y, además:

| Función | En las gafas | En el PC |
|---|---|---|
| LiveView | [Tinkerglass](https://tinkerglass.org) con su mod **Screen Cast**, o solo el firmware de la propia DJI | Windows 10 2004 o posterior, de 64 bits |
| VTX | Tinkerglass con su mod **PC Display**, o Visor con **PC Sim**. En las Goggles N3, Tinkerglass con el mod **[PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3)** | Windows 10 2004 o posterior, de 64 bits, y una tarjeta NVIDIA como tarjeta gráfica principal, con el controlador 570 o posterior. Las tarjetas AMD e Intel son [experimentales](#tienes-una-tarjeta-amd-o-intel) |
| DVR | Nada: trabaja con los archivos de la tarjeta de memoria | Windows 10 2004 o posterior, de 64 bits. Las imágenes mejoradas usan la tarjeta gráfica |

Tinkerglass debe ser la versión **0.5.0 o posterior**, con Screen Cast 0.5.0 y PC Display 0.6.0 o posteriores. A 25 de diciembre de
2026, su sitio web todavía instala la 0.4.0, que no funciona con Goggles Utils, y la 0.5.0 solo existe en versiones de desarrollo,
como la de [dev.tinkerglass.org](https://dev.tinkerglass.org) y la de su
[línea de comandos](https://github.com/tinkerglass-org/tinkerglass#quick-start). LiveView desde DJI y VTX hacia Visor no necesitan
Tinkerglass.

En las **Goggles N3** solo se probó VTX, desde Windows, con PC Sim N3 0.1.2. LiveView desde DJI no funciona en ellas: su menú no
tiene la opción que necesita.

La aplicación de Android necesita Android 10 o posterior, y no requiere root.

## Instalación en Windows

1. Descarga `goggles-utils-<versión>.exe` de la página de
   [Releases](https://github.com/vsserafim/goggles-utils/releases) y ábrelo. No pide permisos de administrador.
2. El instalador aún no tiene firma digital, así que Windows puede mostrar “Windows protegió su PC”. Comprueba que el archivo
   venga de la página de Releases y que su SHA-256 coincida con el de `SHA256SUMS.txt` (`Get-FileHash <archivo>` en
   PowerShell), y luego elige **Más información** y **Ejecutar de todas formas**. Con el Control inteligente de aplicaciones
   activado, Windows 11 puede bloquearlo, y no permite hacer una excepción para una aplicación concreta.

La aplicación se abre en el idioma de Windows. Para cambiarlo, usa el cuadro de la esquina superior derecha.

La aplicación de Android es `goggles-utils-<versión>.apk`, en la misma página. La [guía de Android](android/README.md#install), en
inglés, explica cómo instalarla.

Este software usa código de [FFmpeg](https://ffmpeg.org), con licencia
[LGPLv2.1 o posterior](windows/ffmpeg/COPYING.LGPLv2.1), como un programa aparte. El código fuente de FFmpeg acompaña
a cada versión publicada.

## Primeros pasos

**Con Tinkerglass en las Goggles 3**, conecta las gafas y espera a que terminen de iniciarse. En Windows, haz clic en **Conectar**, en
LiveView, o en **Transmitir**, en VTX. En Android, activa **OTG Wired Connection** en las gafas, en Settings > About, y abre
**LiveView** o **VTX**. Screen Cast y PC Display se abren solos, y no hay ninguna red que configurar.

**Con las Goggles N3**, para VTX en Windows:

1. Instala el mod [PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3), conecta el cable y espera a que las gafas terminen
   de iniciarse.
2. En las gafas, en la fila **tinkerglass** del menú, abre **Mods > PC Sim N3 > Open**.
3. En VTX, elige **Goggles N3: Tinkerglass (PC Sim)** como destino. La primera vez, haz clic en **Configurar red** y acepta la
   solicitud de permisos de administrador. Luego haz clic en **Transmitir**. El botón Atrás de las gafas cierra PC Sim N3.

**Sin Tinkerglass**, en las Goggles 3:

1. Conecta el cable y, en las gafas, activa **OTG Wired Connection**, en Settings > About.
2. En Windows, la primera vez, haz clic en **Configurar red** y acepta la solicitud de permisos de administrador.
3. Para LiveView, en las gafas, mueve el botón 5D hacia atrás y activa **Share Liveview to Mobile Device via Wi-Fi**: el
   vídeo llega por el cable, pero solo con esa opción activada. Sin ningún dron vinculado, activa también **Camera View
   Recording**, en Settings > Camera > Advanced Camera Settings. Luego, en Windows, elige **DJI (red USB)** como fuente y haz
   clic en **Conectar**. En Android, abre **LiveView**.
4. Para VTX, abre **More > PC Sim** en las gafas, con VisorSim cerrado en el PC. Luego, en Windows, elige
   **Goggles 3: Visor (PC Sim)** como destino y haz clic en **Transmitir**. En Android, abre **VTX** y cambia **Destino** a
   **Visor (PC Sim)**.

**Para el DVR**, arrastra los archivos de la tarjeta de memoria a la ventana y haz clic en **Convertir**. Los originales no
se modifican.

El resto está en las guías (en inglés): **[Windows](windows/README.md)** y **[Android](android/README.md)**.

## Privacidad

No hay cuentas, anuncios ni telemetría, y no busca actualizaciones. Goggles Utils solo se comunica con las gafas, por USB, a
menos que escribas otra dirección para hacer pruebas. Las grabaciones, los ajustes y el registro de diagnóstico se quedan en
tu dispositivo hasta que los compartas. En Android, la VPN es local y solo lleva el tráfico entre la aplicación y las gafas,
y el servicio de accesibilidad del panel táctil no puede leer la pantalla.

## Cómo ayudar

Los informes, las traducciones y el código son bienvenidos, en inglés o en portugués: consulta
[CONTRIBUTING.md](CONTRIBUTING.md). Lo que cambió en cada versión está en [CHANGELOG.md](CHANGELOG.md), y los problemas de
seguridad se comunican como indica [SECURITY.md](SECURITY.md).

| Carpeta | Qué contiene |
|---|---|
| `windows/` | La aplicación y la línea de comandos, en C++, con el script de compilación, el instalador y las traducciones |
| `android/` | La aplicación, en Kotlin |
| `testing/` | Unas gafas simuladas, para probar sin las reales, en Python y Go, y un generador de grabaciones del DVR |
| `docs/` | Las imágenes de estas páginas |

En el código, los comentarios están en inglés. Muchos nombres siguen en portugués, el idioma del autor.

## De dónde viene

LiveView empezó como una copia modificada de [knpuma/goggle-3-liveview](https://github.com/knpuma/goggle-3-liveview), de
cuando estaba bajo la licencia MIT. VTX empezó como una aplicación aparte, pcsim-vtx, del autor de esta. La conversión del
DVR es una reescritura en C++ de [Visor-Mods/dvr-decoder](https://github.com/Visor-Mods/dvr-decoder), y las imágenes Mejorada
y Mejorada con IA se añadieron aquí. Gracias a sus autores, al proyecto [Tinkerglass](https://github.com/tinkerglass-org),
que documenta sus protocolos, y a [third-eye](https://github.com/wllm-rbnt/third-eye).

## Licencia

[MIT](LICENSE). Lo que es de otras personas, con sus licencias, está en [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md), que
también tiene notas sobre las patentes de códecs.

Este trabajo no ha sido autorizado, patrocinado ni aprobado de ningún otro modo por DJI, y no está afiliado a DJI, Visor, el
proyecto Tinkerglass ni NVIDIA, ni cuenta con su respaldo. DJI y los nombres de los productos de DJI son marcas comerciales
de SZ DJI Technology Co., Ltd. NVIDIA es una marca comercial y/o una marca registrada de NVIDIA Corporation en EE. UU. y en
otros países. Todos los demás nombres pertenecen a sus respectivos propietarios, y se usan solo para decir con qué funciona
este software.
