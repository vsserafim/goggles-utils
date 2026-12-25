// dvr_ai.hlsl: the input and the output of the network that doubles the size of the DVR image. dvr_ai.h calls
// them, and runs the network in between. The network wants the image in RGB, from 0 to 1, one plane per color, in
// 16-bit numbers, and returns what to add to it in each quarter of a pixel.

#define ASSINATURA "RootConstants(num32BitConstants = 3, b0), UAV(u0), UAV(u1), UAV(u2)"

cbuffer Medidas : register(b0) {
    uint l, a;       // of the input image
    float devolve;   // how much of the texture that the network smoothed out comes back
};

RWByteAddressBuffer entrada : register(u0);
RWByteAddressBuffer rede : register(u1);
RWByteAddressBuffer saida : register(u2);

uint ler_byte(RWByteAddressBuffer b, uint i) { return (b.Load(i & ~3) >> (8 * (i & 3))) & 255; }
float ler_meio(RWByteAddressBuffer b, uint i) { return f16tof32(b.Load((2 * i) & ~3) >> (16 * (i & 1))); }
float ler_real(uint i) { return asfloat(rede.Load(4 * i)); }

// BT.709, limited range, both ways.
float3 em_rgb(float3 c) {
    c = float3((c.x - 16) / 219, (c.yz - 128) / 224);
    return float3(c.x + 1.5748 * c.z, c.x - 0.187324 * c.y - 0.468124 * c.z, c.x + 1.8556 * c.y);
}
float3 em_yuv(float3 c) {
    const float y = dot(c, float3(0.2126, 0.7152, 0.0722));
    return float3(16 + 219 * y, 128 + 224 * float2((c.z - y) / 1.8556, (c.x - y) / 1.5748));
}

float cor(uint de, float2 p) {  // bilinear, in the half-size plane
    const int2 t = int2(l / 2, a / 2), i = (int2)floor(p);
    const float2 f = p - i;
    const int2 q = clamp(i, 0, t - 1), r = clamp(i + 1, 0, t - 1);
    return lerp(lerp(ler_byte(entrada, de + q.y * t.x + q.x), ler_byte(entrada, de + q.y * t.x + r.x), f.x),
                lerp(ler_byte(entrada, de + r.y * t.x + q.x), ler_byte(entrada, de + r.y * t.x + r.x), f.x), f.y);
}

[RootSignature(ASSINATURA)]
[numthreads(8, 8, 1)]
void entrar_na_rede(uint3 id : SV_DispatchThreadID) {  // two pixels at a time, which is what fits in a word
    if (id.x * 2 >= l || id.y >= a) return;
    float3 c[2];
    [unroll] for (uint i = 0; i < 2; i++) {
        const uint2 p = uint2(id.x * 2 + i, id.y);
        const float2 q = (p + 0.5) / 2 - 0.5;
        c[i] = saturate(em_rgb(float3(ler_byte(entrada, p.y * l + p.x), cor(l * a, q), cor(l * a * 5 / 4, q))));
    }
    [unroll] for (uint k = 0; k < 3; k++) rede.Store(2 * (k * l * a + id.y * l + id.x * 2), f32tof16(c[0][k]) | (f32tof16(c[1][k]) << 16));
}

// u0: the image that went into the network; u1: where to write; u2: what the network gave: 12 planes, with the 4 quarters
// of a pixel of each color. Out come the luma at twice the size and, at the old one, the colors and the missing luma.
[RootSignature(ASSINATURA)]
[numthreads(8, 8, 1)]
void abrir_saida(uint3 id : SV_DispatchThreadID) {
    if (id.x >= l || id.y >= a) return;
    const uint n = l * a, p = id.y * l + id.x;
    const float3 base = float3(ler_meio(entrada, p), ler_meio(entrada, n + p), ler_meio(entrada, 2 * n + p));
    float3 soma = 0;
    [unroll] for (uint q = 0; q < 4; q++) {
        const float3 c = em_yuv(saturate(base + float3(ler_meio(saida, q * n + p), ler_meio(saida, (4 + q) * n + p), ler_meio(saida, (8 + q) * n + p))));
        rede.Store(4 * ((2 * id.y + q / 2) * 2 * l + 2 * id.x + q % 2), asuint(c.x));
        soma += c / 4;
    }
    rede.Store(4 * (4 * n + p), asuint(em_yuv(base).x - soma.x));
    rede.Store(4 * (5 * n + p), asuint(soma.y));
    rede.Store(4 * (6 * n + p), asuint(soma.z));
}

float4 cubica(float f) {
    return float4(((-0.5 * f + 1) * f - 0.5) * f, (1.5 * f - 2.5) * f * f + 1, ((-1.5 * f + 2) * f + 0.5) * f, (0.5 * f - 0.5) * f * f);
}

float acabar_luz(int2 p) {
    const int2 grande = int2(2 * l, 2 * a), pequeno = int2(l, a);
    const float aqui = ler_real(p.y * grande.x + p.x);
    // What the network smoothed out, from the frame before it.
    const float2 q = (p + 0.5) / 2 - 0.5;
    const int2 i = (int2)floor(q);
    const float4 wx = cubica(q.x - i.x), wy = cubica(q.y - i.y);
    float volta = 0;
    int n;
    [unroll] for (n = 0; n < 16; n++) {
        const int2 o = clamp(i + int2(n & 3, n >> 2) - 1, 0, pequeno - 1);
        volta += wx[n & 3] * wy[n >> 2] * ler_real(4 * l * a + o.y * l + o.x);
    }
    // The sharpness and the contrast, as in the image without the network.
    float media = 0, pesos = 0;
    [unroll] for (n = 0; n < 49; n++) {
        const int2 d = int2((uint)n % 7, (uint)n / 7) - 3, o = clamp(p + d, 0, grande - 1);
        const float w = exp(-dot(d, d) / 3.92);
        media += w * ler_real(o.y * grande.x + o.x);
        pesos += w;
    }
    const float d = aqui - media / pesos;
    const float y = aqui + devolve * volta + 0.5 * clamp(0.6 * sign(d) * max(abs(d) - 0.6, 0), -9, 9);
    const float v = clamp((y - 16) / 219, -0.05, 1.08);
    return 16 + 219 * (v - 0.03 * sin(6.2831853 * saturate(v)));
}

uint em_bytes(float4 v) {
    const uint4 b = (uint4)clamp(v + 0.5, 0, 255);
    return b.x | b.y << 8 | b.z << 16 | b.w << 24;
}

[RootSignature(ASSINATURA)]
[numthreads(8, 8, 1)]
void fechar_saida(uint3 id : SV_DispatchThreadID) {  // the luma and, on top of it, the colors: four pixels at a time
    if (id.x * 4 >= 2 * l || id.y >= 2 * a) return;
    const uint n = l * a, x = id.x * 4;
    float4 v = 0;
    uint i;
    [loop] for (i = 0; i < 4; i++) v += acabar_luz(int2(x + i, id.y)) * (i == uint4(0, 1, 2, 3));  // the loop cannot write to v[i]
    saida.Store(id.y * 2 * l + x, em_bytes(v));
    if (x >= l || id.y >= a) return;
    [unroll] for (uint c = 0; c < 2; c++) {
        [unroll] for (i = 0; i < 4; i++) v[i] = 128 + (ler_real((5 + c) * n + id.y * l + x + i) - 128) * 1.06;
        saida.Store((4 + c) * n + id.y * l + x, em_bytes(v));
    }
}
