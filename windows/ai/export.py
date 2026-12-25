"""Takes from realesr-general-x4v3.pth, of Real-ESRGAN, the weights that dvr_ai.h reads.

Only the numbers are kept, in 16 bits, in the order of the layers: of each convolution, the kernel and the bias, and the
slope of the PReLU that comes after it. The last convolution gives four times the size, in 16 pixels per color; here it
already comes out as the average of each 2 × 2, which is twice the size. Needs PyTorch. Usage, from any folder:

    curl -LO https://github.com/xinntao/Real-ESRGAN/releases/download/v0.2.5.0/realesr-general-x4v3.pth
    python export.py realesr-general-x4v3.pth    # writes realesr-general-x4v3.bin next to this file
"""
import sys
from pathlib import Path

import torch


def main():
    pesos = torch.load(sys.argv[1], map_location="cpu", weights_only=True)["params"]
    ultima = max(int(n.split(".")[1]) for n in pesos)
    with open(Path(__file__).with_name("realesr-general-x4v3.bin"), "wb") as saida:
        for nome, t in pesos.items():  # in the order of the layers, the weight before the bias
            if nome.startswith(f"body.{ultima}."):
                t = t.reshape(3, 2, 2, 2, 2, *t.shape[1:]).mean((2, 4)).reshape(12, *t.shape[1:])
            saida.write(t.numpy().astype("<f2").tobytes())


if __name__ == "__main__":
    main()
