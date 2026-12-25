// dvr_gpu.hlsl: the enhanced image of the DVR, on the graphics card. Each function with [numthreads] is a pass, and
// build.ps1 compiles it; dvr_gpu.h chains them.
//
// A field of analog video has half the lines, and its noise changes from one field to the next. The missing
// lines and the average that removes the noise come from the neighboring fields, with each piece moved to where
// it was at this instant. The path of each piece is the flow: a search with patches of 8x8, from the reduced frame to
// the largest, on the idea of DIS (Kroeger et al., "Fast Optical Flow using Dense Inverse Search", 2016). The refinement
// follows the equations and the default parameters of OpenCV's VariationalRefinement, written here in HLSL.
// The credit is in THIRD_PARTY_NOTICES.md.
//
// The luma goes from 0 to 255 everywhere. The frames are kept in a circular queue, in slices of a texture.

cbuffer Passo : register(b0) {
    int2 tam;            // of what is written
    int k, vizinhos;     // the frame, in the queue, and how many neighbors it has
    int4 viz[4];         // the neighbors, in the queue
    uint4 de_baixo;      // one bit per place in the queue: the real lines are the bottom ones
    uint4 emprestado;    // the same: the field was shifted half a line, and is not real
    float4 ruido[2];     // the standard deviation of the noise in each eighth of the brightness range
    float2 direcao;      // of the blur
    float sigma, ganho;
    int nivel, primeiro;  // of the flow search; primeiro: there is no smaller level to start from
    float forca, livre;
};

static const int NA_FILA = 64;  // the one in dvr_gpu.h

SamplerState suave : register(s0);  // bilinear, and the edge repeats

int vizinho(int i) { return viz[i >> 2][i & 3]; }
bool bit(uint4 b, int fatia) { return (b[(uint)fatia >> 5] >> ((uint)fatia & 31)) & 1; }

float ruido_em(float luz) {
    const float x = clamp((luz - 16) / 32, 0, 7);
    const int i = min((int)x, 6);
    return lerp(ruido[i >> 2][i & 3], ruido[(i + 1) >> 2][(i + 1) & 3], x - i);
}

// --- The first guess: each field becomes a frame --------------------------------------------

Texture2DArray<float4> campos : register(t0);
RWTexture2DArray<float4> quadro : register(u0);

// The line of the frame where the field has something to say; the other lines of the frame are not its own.
float4 linha(int x, int y, int fatia) {
    uint l, a, n;
    campos.GetDimensions(l, a, n);
    const int b = bit(de_baixo, fatia);
    return 255 * campos.Load(int4(clamp(x, 0, (int)l - 1), clamp((y - b) >> 1, 0, (int)a - 1), fatia, 0));
}

[numthreads(8, 8, 1)]
void inicial(uint3 id : SV_DispatchThreadID) {
    const int x = id.x, y = id.y;
    if (any((int2)id.xy >= tam)) return;
    const int b = bit(de_baixo, k);
    if ((y & 1) == b) {
        quadro[int3(x, y, k)] = linha(x, y, k);
        return;
    }
    // The bulk comes from the lines above and below, and the fine detail from what the fields before and after
    // have in this line beyond what they have in its neighbors. The weights came from a regression, on flight scenes.
    const float4 cima = linha(x, y - 1, k), baixo = linha(x, y + 1, k);
    const float4 antes = linha(x, y, viz[0].y), depois = linha(x, y, viz[0].z), no_tempo = (antes + depois) / 2;
    const float4 em_volta = linha(x, y - 2, viz[0].y) + linha(x, y + 2, viz[0].y) + linha(x, y - 2, viz[0].z) + linha(x, y + 2, viz[0].z);
    const float4 palpite = 0.447 * (cima + baixo) + 0.0101 * (linha(x, y - 3, k) + linha(x, y + 3, k)) + 0.1962 * (antes + depois) - 0.07665 * em_volta;
    // It does not stray from what those two fields show by more than the image changed: if still, the line is theirs. The
    // shape of the filter and this limit follow yadif and bwdif, from FFmpeg (Michael Niedermayer, James Darnley,
    // Thomas Mundt), and the three-field one by Martin Weston, of the BBC; the code and the weights are our own.
    const float4 passado = (abs(linha(x, y - 1, viz[0].x) - cima) + abs(linha(x, y + 1, viz[0].x) - baixo)) / 2;
    const float4 futuro = (abs(linha(x, y - 1, viz[0].w) - cima) + abs(linha(x, y + 1, viz[0].w) - baixo)) / 2;
    const float4 mexeu = max(abs(antes - depois) / 2, max(passado, futuro));
    quadro[int3(x, y, k)] = clamp(palpite, no_tempo - mexeu, no_tempo + mexeu);
}

// --- Tools ----------------------------------------------------------------------------------

Texture2DArray<float4> origem : register(t0);
RWTexture2DArray<float4> destino : register(u0);

// A Gaussian blur, one direction at a time. From slice k to the same one, or from all those of the neighbors.
[numthreads(8, 8, 1)]
void borrar(uint3 id : SV_DispatchThreadID) {
    if (any((int2)id.xy >= tam)) return;
    const int raio = (int)ceil(3 * sigma), fatia = vizinhos ? (int)id.z : nivel;
    float4 soma = 0;
    float pesos = 0;
    for (int i = -raio; i <= raio; i++) {
        const float p = exp(-i * i / (2 * sigma * sigma));
        soma += p * origem.Load(int4(clamp((int2)id.xy + i * (int2)direcao, 0, tam - 1), fatia, 0));
        pesos += p;
    }
    destino[int3(id.xy, vizinhos ? (int)id.z : primeiro)] = ganho * soma / pesos;
}

[numthreads(8, 8, 1)]
void reduzir(uint3 id : SV_DispatchThreadID) {
    if (any((int2)id.xy >= tam)) return;
    destino[int3(id.xy, k)] = origem.SampleLevel(suave, float3((id.xy + 0.5) / tam, nivel), 0);
}

// --- The flow -------------------------------------------------------------------------------

Texture2DArray<float> luz : register(t0);       // the frames, at the size of this level
Texture2DArray<float4> anterior : register(t1);  // the flow of the smaller level, or the patches of the previous pass
Texture2DArray<float4> molde : register(t2);     // the luma of frame k and its gradient
RWTexture2DArray<float4> retalhos : register(u0);

static const int LADO = 8, PASSO = 4;

struct Retalho {
    float3 inverso;  // of the symmetric 2x2 matrix
    float2 media;    // of the gradient
};

int2 canto(int2 p) { return p * PASSO - (LADO - PASSO) / 2; }

float ler_luz(int2 p, int2 t) { return luz.Load(int4(clamp(p, 0, t - 1), k, 0)); }

[numthreads(8, 8, 1)]
void inclinar(uint3 id : SV_DispatchThreadID) {
    if (any((int2)id.xy >= tam)) return;
    const int2 p = id.xy;
    retalhos[int3(p, 0)] = float4(ler_luz(p, tam), (ler_luz(p + int2(1, 0), tam) - ler_luz(p - int2(1, 0), tam)) / 2,
                                  (ler_luz(p + int2(0, 1), tam) - ler_luz(p - int2(0, 1), tam)) / 2, 0);
}

Retalho ler_retalho(int2 c, int2 t) {
    Retalho r;
    float3 m = 0;
    float2 g = 0;
    for (int i = 0; i < LADO * LADO; i++) {
        const float2 s = molde.Load(int4(clamp(c + int2(i & 7, i >> 3), 0, t - 1), 0, 0)).yz;
        m += float3(s.x * s.x, s.x * s.y, s.y * s.y);
        g += s;
    }
    const float n = LADO * LADO;
    m -= float3(g.x * g.x, g.x * g.y, g.y * g.y) / n;
    m.xz += 0.35 * n;  // in a smooth patch, it stays where it is
    r.inverso = float3(m.z, -m.y, m.x) / (m.x * m.z - m.y * m.y);
    r.media = g / n;
    return r;
}

// How much the patch differs from the other frame at that displacement, apart from the difference in brightness.
float comparar_retalho(Retalho r, int2 c, float2 u, int fatia, int2 t, out float2 inclina) {
    float soma = 0, quadrados = 0;
    float2 puxa = 0;
    [loop] for (int i = 0; i < LADO * LADO; i++) {
        const int2 p = clamp(c + int2(i & 7, i >> 3), 0, t - 1);
        const float3 m = molde.Load(int4(p, 0, 0)).xyz;
        const float d = luz.SampleLevel(suave, float3((p + u + 0.5) / t, fatia), 0) - m.x;
        soma += d;
        quadrados += d * d;
        puxa += d * m.yz;
    }
    inclina = puxa - soma * r.media;
    return (quadrados - soma * soma / (LADO * LADO)) / (LADO * LADO);
}

float4 descer(Retalho r, int2 c, float2 u, float erro, int fatia, int2 t, int vezes) {
    const float2 comeco = u;
    float2 melhor = u, g;
    [loop] for (int v = 0; v <= vezes; v++) {
        const float e = comparar_retalho(r, c, u, fatia, t, g);
        if (e < erro) {
            erro = e;
            melhor = u;
        } else if (v > 1 && e > erro * 1.02)
            break;
        const float2 anda = float2(r.inverso.x * g.x + r.inverso.y * g.y, r.inverso.y * g.x + r.inverso.z * g.y);
        u -= anda;
        if (dot(anda, anda) < 1e-4 || any(abs(u - comeco) > LADO)) break;
    }
    return float4(melhor, erro, 0);
}

[numthreads(4, 4, 1)]
void procurar(uint3 id : SV_DispatchThreadID) {
    if (any((int2)id.xy >= tam)) return;
    uint3 t;
    luz.GetDimensions(t.x, t.y, t.z);
    const int2 c = canto(id.xy);
    const int fatia = vizinho(id.z);
    const Retalho r = ler_retalho(c, t.xy);
    float2 u = 0, g;
    float erro = comparar_retalho(r, c, u, fatia, t.xy, g);  // still, like the letters of the OSD
    if (!primeiro) {
        const float2 meio = (c + LADO / 2.0) / t.xy;
        const float2 passo = 6.0 / t.xy;
        const float2 lados[5] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (int i = 0; i < 5; i++) {
            const float2 v = 2 * anterior.SampleLevel(suave, float3(meio + lados[i] * passo, id.z), 0).xy;
            const float e = comparar_retalho(r, c, v, fatia, t.xy, g);
            if (e < erro * (i ? 0.95 : 1.05)) {
                erro = e;
                u = v;
            }
        }
    }
    retalhos[id] = descer(r, c, u, erro, fatia, t.xy, primeiro ? 16 : 10);
}

// A patch that got lost takes the path of a neighbor, if it suits it better.
[numthreads(4, 4, 1)]
void espalhar(uint3 id : SV_DispatchThreadID) {
    if (any((int2)id.xy >= tam)) return;
    uint3 t;
    luz.GetDimensions(t.x, t.y, t.z);
    const int2 c = canto(id.xy);
    const int fatia = vizinho(id.z);
    const Retalho r = ler_retalho(c, t.xy);
    const float4 antes = anterior.Load(int4(id, 0));
    float2 u = antes.xy, g;
    float erro = antes.z;
    for (uint i = 0; i < 9; i++) {
        if (i == 4) continue;
        const int2 q = clamp((int2)id.xy + (int2(i % 3, i / 3) - 1) * nivel, 0, tam - 1);
        const float2 v = anterior.Load(int4(q, id.z, 0)).xy;
        if (dot(v - u, v - u) < 0.01) continue;
        const float e = comparar_retalho(r, c, v, fatia, t.xy, g);
        if (e < erro * 0.98) {
            erro = e;
            u = v;
        }
    }
    retalhos[id] = any(u != antes.xy) ? descer(r, c, u, erro, fatia, t.xy, 4) : antes;
}

// The flow of each pixel: the average of the patches that cover it, with more weight for those that get it right.
[numthreads(8, 8, 1)]
void adensar(uint3 id : SV_DispatchThreadID) {
    if (any((int2)id.xy >= tam)) return;
    uint3 n;
    anterior.GetDimensions(n.x, n.y, n.z);
    const int2 p = id.xy, base = (p - PASSO / 2) >> 2;
    const int fatia = vizinho(id.z);
    const float i0 = ler_luz(p, tam);
    float2 soma = 0;
    float pesos = 0;
    for (int j = -1; j <= 2; j++)
        for (int i = -1; i <= 2; i++) {
            const int2 q = clamp(base + int2(i, j), 0, (int2)n.xy - 1);
            const float2 longe = (p - (q * PASSO + PASSO / 2 - 0.5)) / 6;
            const float4 r = anterior.Load(int4(q, id.z, 0));
            const float d = luz.SampleLevel(suave, float3((p + r.xy + 0.5) / tam, fatia), 0) - i0;
            const float w = exp(-2 * dot(longe, longe)) / (max(1, abs(d)) * (1 + 0.05 * r.z));
            soma += w * r.xy;
            pesos += w;
        }
    retalhos[id] = float4(soma / pesos, 0, 0);
}

// The refinement: the flow that best explains the luma and its gradient at each pixel without jumping between
// neighbors, as in the variational method of Brox. The equations are written once, and solved little by little.
Texture2DArray<float4> equacoes_a : register(t2);
Texture2DArray<float4> equacoes_b : register(t3);
RWTexture2DArray<float4> segunda : register(u1);

[numthreads(8, 8, 1)]
void escrever_equacoes(uint3 id : SV_DispatchThreadID) {
    if (any((int2)id.xy >= tam)) return;
    const int2 p = id.xy;
    const float2 u = anterior.Load(int4(id, 0)).xy;
    const float fatia = vizinho(id.z);
    float media[13], muda[13];  // of the luma in the two frames, in a cross and at the corners
    static const int2 onde[13] = {{0, 0}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-2, 0}, {2, 0}, {0, -2}, {0, 2}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    [unroll] for (int i = 0; i < 13; i++) {
        const int2 q = clamp(p + onde[i], 0, tam - 1);
        const float a = ler_luz(q, tam), b = luz.SampleLevel(suave, float3((q + u + 0.5) / tam, fatia), 0);
        media[i] = (a + b) / 2;
        muda[i] = b - a;
    }
    const float ix = (media[2] - media[1]) / 2, iy = (media[4] - media[3]) / 2, iz = muda[0];
    const float ixx = (media[6] - 2 * media[0] + media[5]) / 4, iyy = (media[8] - 2 * media[0] + media[7]) / 4;
    const float ixy = (media[12] - media[11] - media[10] + media[9]) / 4;
    const float ixz = (muda[2] - muda[1]) / 2, iyz = (muda[4] - muda[3]) / 2;
    const float n = 1 / (ix * ix + iy * iy + 0.01), nx = 1 / (ixx * ixx + ixy * ixy + 0.01), ny = 1 / (iyy * iyy + ixy * ixy + 0.01);
    const float w = 2.5 / sqrt(iz * iz * n + 1e-4) * n, g = 5 / sqrt(ixz * ixz * nx + iyz * iyz * ny + 1e-4);
    const float3 a = w * float3(ix * ix, ix * iy, iy * iy) + g * (nx * float3(ixx * ixx, ixx * ixy, ixy * ixy) + ny * float3(ixy * ixy, ixy * iyy, iyy * iyy));
    const float2 b = -w * iz * float2(ix, iy) - g * (nx * ixz * float2(ixx, ixy) + ny * iyz * float2(ixy, iyy));
    retalhos[id] = float4(a, 0);
    segunda[id] = float4(b + float2(a.x * u.x + a.y * u.y, a.y * u.x + a.z * u.y), 0, 0);
}

[numthreads(8, 8, 1)]
void resolver(uint3 id : SV_DispatchThreadID) {
    if (any((int2)id.xy >= tam)) return;
    const float2 u = anterior.Load(int4(id, 0)).xy;
    float3 a = equacoes_a.Load(int4(id, 0)).xyz;
    float2 b = equacoes_b.Load(int4(id, 0)).xy;
    static const int2 lados[4] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    for (int i = 0; i < 4; i++) {
        const int2 q = (int2)id.xy + lados[i];
        if (any(q < 0) || any(q >= tam)) continue;
        const float2 v = anterior.Load(int4(q, id.z, 0)).xy;
        const float w = forca / sqrt(dot(v - u, v - u) + 0.0025);
        a.xz += w;
        b += w * v;
    }
    const float2 novo = float2(a.z * b.x - a.y * b.y, a.x * b.y - a.y * b.x) / (a.x * a.z - a.y * a.y + 1e-6);
    retalhos[id] = float4(novo, 0, 0);
}

// --- How much noise there is ----------------------------------------------------------------

Texture2DArray<float4> fluxo : register(t1);
Texture2DArray<float> liso : register(t2);  // the frames, slightly blurred
RWByteAddressBuffer contagem : register(u0);

static const int FAIXAS = 8, DEGRAUS = 256;  // of the difference, in steps of 0.25

float4 cubica(float f) {
    return float4(((-0.5 * f + 1) * f - 0.5) * f, (1.5 * f - 2.5) * f * f + 1, ((-1.5 * f + 2) * f + 0.5) * f, (0.5 * f - 0.5) * f * f);
}

// What is left between a field and the next one of the same lines, with each pixel moved to its place.
[numthreads(8, 8, 1)]
void medir(uint3 id : SV_DispatchThreadID) {  // tam is that of the field
    if (any((int2)id.xy < int2(16, 8)) || any((int2)id.xy >= tam - int2(16, 8))) return;
    const int b = bit(de_baixo, k), b2 = bit(de_baixo, viz[0].x);
    const int2 p = int2(id.x, id.y * 2 + b);
    const float2 u = 2 * fluxo.SampleLevel(suave, float3((p + 0.5) / float2(tam.x, tam.y * 2), 0), 0).xy;
    const float2 q = float2(p.x + u.x, (p.y + u.y - b2) / 2);
    const int2 i = (int2)floor(q);
    const float4 wx = cubica(q.x - i.x), wy = cubica(q.y - i.y);
    float v = 0;
    for (int n = 0; n < 16; n++)
        v += wx[n & 3] * wy[n >> 2] * campos.Load(int4(clamp(i + int2(n & 3, n >> 2) - 1, 0, tam - 1), viz[0].x, 0)).x;
    const float d = 255 * abs(v - campos.Load(int4(id.xy, k, 0)).x);
    const uint faixa = min((uint)(liso.Load(int4(p, k, 0)) / 32), FAIXAS - 1);
    contagem.InterlockedAdd(4 * (faixa * DEGRAUS + min((uint)(d * 4 + 0.5), DEGRAUS - 1)), 1);
}

// --- The sum of the neighbors ---------------------------------------------------------------

Texture2DArray<float4> diferencas : register(t3);
Texture2DArray<float4> de_partida : register(t4);  // the first guess of each frame
RWTexture2DArray<float4> resto : register(u1);

float2 caminho(float2 uv, int z) { return 2 * fluxo.SampleLevel(suave, float3(uv, z), 0).xy; }

[numthreads(8, 8, 1)]
void comparar(uint3 id : SV_DispatchThreadID) {
    if (any((int2)id.xy >= tam)) return;
    const float2 uv = (id.xy + 0.5) / tam;
    destino[id] = abs(liso.SampleLevel(suave, float3(uv + caminho(uv, id.z) / tam, vizinho(id.z)), 0) - liso.Load(int4(id.xy, k, 0)));
}

float de_verdade(int y, int fatia) { return ((y & 1) == (int)bit(de_baixo, fatia)) ? (bit(emprestado, fatia) ? 0.4 : 1) : 0.1; }

// The weight of a neighbor: how alike it is around this pixel, for the noise there is, and how close it is in time.
float parecido(float d, float s, int z) {
    const float h = 1 + forca * s;
    const int longe = abs(vizinho(z) - k), quando = min(longe, NA_FILA - longe);
    return exp(-d * d / (h * h) - livre * (quando - 1));
}

[numthreads(8, 8, 1)]
void juntar(uint3 id : SV_DispatchThreadID) {
    if (any((int2)id.xy >= tam)) return;
    const int2 p = id.xy;
    const float2 uv = (p + 0.5) / tam;
    const float s = ruido_em(liso.Load(int4(p, k, 0))), aqui = de_partida.Load(int4(p, k, 0)).x, m = de_verdade(p.y, k);
    float soma = aqui * m, pesos = m;
    [loop] for (int z = 0; z < vizinhos; z++) {
        const float q = parecido(diferencas.Load(int4(p, z, 0)).x, s, z);
        if (q < 0.002) continue;
        const int fatia = vizinho(z);
        const float2 onde = p + caminho(uv, z);
        const int2 i = (int2)floor(onde);
        const float2 f = onde - i;
        const float4 wx = cubica(f.x), wy = cubica(f.y);
        float v = 0;
        [unroll] for (int n = 0; n < 16; n++)
            v += wx[n & 3] * wy[n >> 2] * de_partida.Load(int4(clamp(i + int2(n & 3, n >> 2) - 1, 0, tam - 1), fatia, 0)).x;
        const float r = lerp(de_verdade(i.y, fatia), de_verdade(i.y + 1, fatia), f.y);
        soma += q * r * r * v;
        pesos += q * r * r;
    }
    const float media = soma / pesos, d = aqui - media, conta = m > 0.3;
    destino[int3(p, 0)] = media;
    resto[int3(p, 0)] = float4(d * d * conta, conta, 0, 0);
}

[numthreads(8, 8, 1)]
void juntar_cor(uint3 id : SV_DispatchThreadID) {
    if (any((int2)id.xy >= tam)) return;
    const float2 uv = (id.xy + 0.5) / tam;
    const float s = ruido_em(liso.SampleLevel(suave, float3(uv, k), 0));
    float2 soma = de_partida.Load(int4(id.xy, k, 0)).xy;
    float pesos = 1;
    for (int z = 0; z < vizinhos; z++) {
        const float q = parecido(diferencas.SampleLevel(suave, float3(uv, z), 0).x, s, z);
        soma += q * de_partida.SampleLevel(suave, float3(uv + caminho(uv, z) / (2 * tam), vizinho(z)), 0).xy;
        pesos += q;
    }
    destino[int3(id.xy, 0)] = float4(soma / pesos, 0, 0);
}

// What the average erased beyond what the noise explains was texture, and comes back.
Texture2DArray<float4> media_dos_vizinhos : register(t5);
Texture2DArray<float4> sobra : register(t6);

[numthreads(8, 8, 1)]
void devolver(uint3 id : SV_DispatchThreadID) {
    if (any((int2)id.xy >= tam)) return;
    const float media = media_dos_vizinhos.Load(int4(id.xy, 0, 0)).x, s = 1.15 * ruido_em(liso.Load(int4(id.xy, k, 0)));
    const float2 r = sobra.Load(int4(id.xy, 0, 0)).xy;
    const float e = r.x / (r.y + 1e-3), volta = saturate((e - s * s) / (e + 1e-3));
    destino[int3(id.xy, nivel)] = lerp(media, de_partida.Load(int4(id.xy, k, 0)).x, volta);
    resto[int3(id.xy, 0)] = volta;
}

[numthreads(8, 8, 1)]
void devolver_cor(uint3 id : SV_DispatchThreadID) {
    if (any((int2)id.xy >= tam)) return;
    const float volta = sobra.SampleLevel(suave, float3((id.xy + 0.5) / tam, 0), 0).x;
    destino[int3(id.xy, 0)] = lerp(media_dos_vizinhos.Load(int4(id.xy, 0, 0)), de_partida.Load(int4(id.xy, k, 0)), volta);
}

// --- The finishing --------------------------------------------------------------------------

Texture2DArray<float> imagem : register(t0);
Texture2DArray<float4> estatistica : register(t1);  // the average around it and that of the squares
Texture2DArray<float4> textura : register(t2);      // how much came back, blurred

[numthreads(8, 8, 1)]
void quadrados(uint3 id : SV_DispatchThreadID) {
    if (any((int2)id.xy >= tam)) return;
    const float v = imagem.Load(int4(id.xy, 0, 0));
    destino[int3(id.xy, 0)] = float4(v, v * v, 0, 0);
}

float ler(int2 p) { return imagem.Load(int4(clamp(p, 0, tam - 1), 0, 0)); }

// Where the image is smooth, the remaining noise is removed by averaging the similar patches around it (non-local means).
[numthreads(8, 8, 1)]
void limpar(uint3 id : SV_DispatchThreadID) {
    if (any((int2)id.xy >= tam)) return;
    const int2 p = id.xy;
    const float aqui = ler(p);
    const float2 e = estatistica.Load(int4(p, 0, 0)).xy;
    const float desvio = sqrt(max(0, e.y - e.x * e.x)), s = ruido_em(e.x);
    const float quanto = saturate(1.6 - desvio / (0.9 * s + 0.8)) * (1 - 0.7 * textura.Load(int4(p, 0, 0)).x);
    float soma = aqui, pesos = 1;
    if (quanto > 0) {
        float molde[25];
        uint i;
        [unroll] for (i = 0; i < 25; i++) molde[i] = ler(p + int2(i % 5, i / 5) - 2);
        [loop] for (int y = -7; y <= 7; y++)
            [loop] for (int x = -7; x <= 7; x++) {
                if (!x && !y) continue;
                float d = 0;
                [loop] for (i = 0; i < 25; i++) {
                    const float v = ler(p + int2(x, y) + int2(i % 5, i / 5) - 2) - molde[i];
                    d += v * v;
                }
                const float w = exp(-d / (25 * forca * forca));
                soma += w * ler(p + int2(x, y));
                pesos += w;
            }
    }
    destino[int3(p, 0)] = lerp(aqui, soma / pesos, quanto);
}

void trocar(inout float a, inout float b) {
    const float m = min(a, b);
    b = max(a, b);
    a = m;
}

// The 5x5 median, used to remove the loose dots of a smooth, dark area.
[numthreads(8, 8, 1)]
void mediana(uint3 id : SV_DispatchThreadID) {
    if (any((int2)id.xy >= tam)) return;
    float v[25];
    uint i, j;
    [unroll] for (i = 0; i < 25; i++) v[i] = ler((int2)id.xy + int2(i % 5, i / 5) - 2);
    [unroll] for (i = 0; i < 13; i++)  // only up to the middle one
        [unroll] for (j = i + 1; j < 25; j++) trocar(v[i], v[j]);
    destino[int3(id.xy, 0)] = float4(v[12], v[12] * v[12], 0, 0);
}

[numthreads(8, 8, 1)]
void tirar_pontos(uint3 id : SV_DispatchThreadID) {
    if (any((int2)id.xy >= tam)) return;
    const float aqui = ler(id.xy), meio = textura.Load(int4(id.xy, 0, 0)).x;
    const float2 e = estatistica.Load(int4(id.xy, 0, 0)).xy;
    const float s = ruido_em(e.x), desvio = sqrt(max(0, e.y - e.x * e.x)), d = aqui - meio;
    const float tira = saturate(2 - desvio / (0.35 * s + 0.3)) * saturate(6 - abs(d) / s) * saturate((75 - meio) / 20);
    destino[int3(id.xy, 0)] = aqui - tira * d;
}

// Sharpness and contrast, and back to 8 bits.
[numthreads(8, 8, 1)]
void acabar(uint3 id : SV_DispatchThreadID) {
    if (any((int2)id.xy >= tam)) return;
    const float aqui = ler(id.xy), d = aqui - estatistica.Load(int4(id.xy, 0, 0)).x;
    const float y = aqui + forca * clamp(0.6 * sign(d) * max(abs(d) - 0.6, 0), -9, 9);
    const float v = clamp((y - 16) / 219, -0.05, 1.08);
    destino[int3(id.xy, 0)] = (16 + 219 * (v - forca * 0.03 * sin(6.2831853 * saturate(v)))) / 255;
}

[numthreads(8, 8, 1)]
void acabar_cor(uint3 id : SV_DispatchThreadID) {
    if (any((int2)id.xy >= tam)) return;
    const float2 c = 128 + (origem.Load(int4(id.xy, 0, 0)).xy - 128) * (1 + 0.06 * forca);
    destino[int3(id.xy, 0)] = c.x / 255;
    resto[int3(id.xy, 0)] = c.y / 255;
}
