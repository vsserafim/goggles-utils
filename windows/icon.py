"""Generates the icon of Goggles Utils: the goggles in white, with the video that goes in and the one that comes out in orange.

Each size is drawn separately, at 8x and scaled down, and the small ones get a thicker line, so that they do not
turn into a blur. Needs Pillow in the Python for Windows. Usage, from any folder:

    python icon.py                    # writes goggles-utils.ico next to it, and the one for Android
    python icon.py --sample X.png    # and a sample of all the sizes
"""
import sys
from pathlib import Path

from PIL import Image, ImageDraw

TAMANHOS = [16, 20, 24, 32, 40, 48, 64, 128, 256]
AZUL = (23, 43, 69, 255)
BRANCO = (245, 247, 250, 255)
LARANJA = (255, 138, 31, 255)
SUPER = 8


def seta(d, x0, x1, y, meia, traco, cor):
    """A horizontal arrow from x0 to x1, with the tip at x1."""
    lado = 1 if x1 > x0 else -1
    d.line([x0, y, x1 - lado * meia, y], fill=cor, width=round(traco))
    d.polygon([(x1, y), (x1 - lado * meia * 1.25, y - meia), (x1 - lado * meia * 1.25, y + meia)], fill=cor)


def desenhar(n, com_fundo=True):
    s = n * SUPER
    u = s / 256.0  # the drawing is in 256 units
    img = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    if com_fundo:
        d.rounded_rectangle([0, 0, s - 1, s - 1], radius=48 * u, fill=AZUL)

    def p(*v):
        return [x * u for x in v]

    traco = max(SUPER * 1.6, 15 * u)
    # The head strap, on both sides, and the body of the goggles.
    d.rounded_rectangle(p(14, 100, 40, 150), radius=8 * u, fill=BRANCO)
    d.rounded_rectangle(p(216, 100, 242, 150), radius=8 * u, fill=BRANCO)
    d.rounded_rectangle(p(34, 62, 222, 188), radius=40 * u, fill=AZUL, outline=BRANCO, width=round(traco))
    # The nose notch, at the bottom.
    if n >= 24:
        d.polygon([tuple(p(110, 186)), tuple(p(128, 166)), tuple(p(146, 186))], fill=BRANCO)
    # The video that goes to the goggles and the one that comes from them.
    meia = (20 if n >= 32 else 24) * u
    seta(d, *p(70, 186, 104), meia, traco, LARANJA)
    seta(d, *p(186, 70, 146), meia, traco, LARANJA)
    return img.resize((n, n), Image.LANCZOS)


def main():
    aqui = Path(__file__).resolve().parent
    imagens = [desenhar(n) for n in TAMANHOS]
    destino = aqui / "goggles-utils.ico"
    imagens[-1].save(destino, format="ICO", sizes=[(n, n) for n in TAMANHOS], append_images=imagens[:-1])
    print(destino)
    # On Android, the background is a separate color, and the drawing fits in the circle that every launcher shows: 66 of
    # the 108 dp, in xxxhdpi.
    frente = Image.new("RGBA", (432, 432), (0, 0, 0, 0))
    frente.paste(desenhar(256, com_fundo=False), (88, 88))
    destino = aqui.parent / "android/src/main/res/drawable-xxxhdpi/icon_foreground.png"
    destino.parent.mkdir(parents=True, exist_ok=True)
    frente.save(destino)
    print(destino)
    if "--sample" in sys.argv:
        caminho = sys.argv[sys.argv.index("--sample") + 1]
        folha = Image.new("RGBA", (sum(TAMANHOS) + 10 * len(TAMANHOS), 256), (255, 255, 255, 255))
        x = 0
        for img in imagens:
            folha.paste(img, (x, 256 - img.height), img)
            x += img.width + 10
        folha.save(caminho)
        print(caminho)


if __name__ == "__main__":
    main()
