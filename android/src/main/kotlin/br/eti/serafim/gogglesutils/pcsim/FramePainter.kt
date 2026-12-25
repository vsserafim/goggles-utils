package br.eti.serafim.gogglesutils.pcsim

import android.graphics.SurfaceTexture
import android.opengl.EGL14
import android.opengl.EGLConfig
import android.opengl.EGLContext
import android.opengl.EGLExt
import android.opengl.EGLSurface
import android.opengl.GLES11Ext
import android.opengl.GLES20
import android.view.Surface
import br.eti.serafim.gogglesutils.Falha
import br.eti.serafim.gogglesutils.R
import br.eti.serafim.gogglesutils.UiText
import java.io.Closeable
import java.nio.ByteBuffer
import java.nio.ByteOrder

/**
 * Keeps the last image that arrived at [entrada] and draws it, when asked, on the surface of the encoder. It is what
 * gives frames at a fixed pace, with the screen still or at 120 Hz. The OpenGL context belongs to the thread that
 * creates the painter, and only that thread uses it.
 */
class FramePainter(private val largura: Int, private val altura: Int) : Closeable {
    private val display = EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY)
    private val config: EGLConfig
    private val contexto: EGLContext
    private val nada: EGLSurface
    private var destino: EGLSurface = EGL14.EGL_NO_SURFACE
    private val textura: SurfaceTexture
    private val matriz = FloatArray(16)
    private val umPonto = ByteBuffer.allocateDirect(4)
    private val lugarDaMatriz: Int
    private val lugarDoCursor: Int
    private val lugarDaCor: Int
    private val lugarDoGanho: Int

    /** Where the device screen is drawn. */
    val entrada: Surface

    /** When the current image was composed, on the clock of [System.nanoTime]. */
    val imagemNs: Long get() = textura.timestamp

    init {
        EGL14.eglInitialize(display, IntArray(1), 0, IntArray(1), 0)
        val configs = arrayOfNulls<EGLConfig>(1)
        val pedido = intArrayOf(
            EGL14.EGL_RED_SIZE, 8, EGL14.EGL_GREEN_SIZE, 8, EGL14.EGL_BLUE_SIZE, 8,
            EGL14.EGL_RENDERABLE_TYPE, EGL14.EGL_OPENGL_ES2_BIT,
            EGL14.EGL_SURFACE_TYPE, EGL14.EGL_WINDOW_BIT or EGL14.EGL_PBUFFER_BIT,
            EGLExt.EGL_RECORDABLE_ANDROID, 1, EGL14.EGL_NONE,
        )
        EGL14.eglChooseConfig(display, pedido, 0, configs, 0, 1, IntArray(1), 0)
        config = configs[0] ?: throw Falha(UiText(R.string.opengl_missing, ingles = "the device has no OpenGL format that the encoder can read"))
        contexto = EGL14.eglCreateContext(
            display, config, EGL14.EGL_NO_CONTEXT, intArrayOf(EGL14.EGL_CONTEXT_CLIENT_VERSION, 2, EGL14.EGL_NONE), 0,
        )
        // Without a target, the context still asks for a surface, to receive the images.
        nada = EGL14.eglCreatePbufferSurface(display, config, intArrayOf(EGL14.EGL_WIDTH, 1, EGL14.EGL_HEIGHT, 1, EGL14.EGL_NONE), 0)
        usar(nada)
        val programa = prepararDesenho()
        lugarDaMatriz = GLES20.glGetUniformLocation(programa, "matriz")
        lugarDoCursor = GLES20.glGetUniformLocation(programa, "cursor")
        lugarDaCor = GLES20.glGetUniformLocation(programa, "cor")
        lugarDoGanho = GLES20.glGetUniformLocation(programa, "ganho")
        val nome = IntArray(1).also { GLES20.glGenTextures(1, it, 0) }[0]
        GLES20.glBindTexture(GLES11Ext.GL_TEXTURE_EXTERNAL_OES, nome)
        for (p in listOf(GLES20.GL_TEXTURE_MIN_FILTER, GLES20.GL_TEXTURE_MAG_FILTER)) {
            GLES20.glTexParameteri(GLES11Ext.GL_TEXTURE_EXTERNAL_OES, p, GLES20.GL_LINEAR)
        }
        textura = SurfaceTexture(nome).apply { setDefaultBufferSize(largura, altura) }
        entrada = Surface(textura)
    }

    /** Sets up the drawing, which is a rectangle the size of the frame, and returns its program. */
    private fun prepararDesenho(): Int {
        fun sombreador(tipo: Int, texto: String) = GLES20.glCreateShader(tipo).also {
            GLES20.glShaderSource(it, texto)
            GLES20.glCompileShader(it)
        }
        val programa = GLES20.glCreateProgram()
        GLES20.glAttachShader(programa, sombreador(GLES20.GL_VERTEX_SHADER, VERTICES))
        GLES20.glAttachShader(programa, sombreador(GLES20.GL_FRAGMENT_SHADER, CORES))
        GLES20.glLinkProgram(programa)
        val ligou = IntArray(1).also { GLES20.glGetProgramiv(programa, GLES20.GL_LINK_STATUS, it, 0) }[0]
        if (ligou == 0) GLES20.glGetProgramInfoLog(programa).let { throw Falha(UiText(R.string.opengl_drawing, it, ingles = "OpenGL refused the drawing: $it")) }
        GLES20.glUseProgram(programa)
        val cantos = ByteBuffer.allocateDirect(32).order(ByteOrder.nativeOrder()).asFloatBuffer()
        cantos.put(floatArrayOf(0f, 0f, 1f, 0f, 0f, 1f, 1f, 1f)).position(0)
        // In OpenGL's memory: it does not hold on to Java's, and garbage collection would change the corners in the
        // middle of the video.
        GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, IntArray(1).also { GLES20.glGenBuffers(1, it, 0) }[0])
        GLES20.glBufferData(GLES20.GL_ARRAY_BUFFER, 32, cantos, GLES20.GL_STATIC_DRAW)
        val canto = GLES20.glGetAttribLocation(programa, "canto")
        GLES20.glEnableVertexAttribArray(canto)
        GLES20.glVertexAttribPointer(canto, 2, GLES20.GL_FLOAT, false, 0, 0)
        return programa
    }

    /** Starts drawing on [s], the surface of an encoder, or nowhere. */
    fun mirar(s: Surface?) {
        usar(nada)
        if (destino != EGL14.EGL_NO_SURFACE) EGL14.eglDestroySurface(display, destino)
        destino = EGL14.EGL_NO_SURFACE
        if (s == null) return
        destino = EGL14.eglCreateWindowSurface(display, config, s, intArrayOf(EGL14.EGL_NONE), 0)
        usar(destino)
        GLES20.glViewport(0, 0, largura, altura)
    }

    private fun usar(s: EGLSurface) {
        if (!EGL14.eglMakeCurrent(display, s, s, contexto)) falhou("eglMakeCurrent")
    }

    /** Takes the last image that arrived, and tells whether it is new. */
    fun puxar(): Boolean {
        val antes = imagemNs
        do {
            val t = imagemNs
            textura.updateTexImage()
        } while (imagemNs != t)
        return imagemNs != antes
    }

    /** Draws the current image, with its light times [ganho], and the cursor in the color [rgb] at [cursor]. */
    fun pintar(ganho: Float, cursor: Lugar?, rgb: Int) {
        textura.getTransformMatrix(matriz)
        GLES20.glUniformMatrix4fv(lugarDaMatriz, 1, false, matriz, 0)
        // OpenGL counts from the bottom up.
        if (cursor == null) GLES20.glUniform2f(lugarDoCursor, -1000f, -1000f)
        else GLES20.glUniform2f(lugarDoCursor, cursor.x, altura - cursor.y)
        GLES20.glUniform1f(lugarDoGanho, ganho)
        GLES20.glUniform3f(lugarDaCor, (rgb shr 16 and 255) / 255f, (rgb shr 8 and 255) / 255f, (rgb and 255) / 255f)
        GLES20.glDrawArrays(GLES20.GL_TRIANGLE_STRIP, 0, 4)
    }

    /** Hands the encoder what was painted, with the time [agoraNs]. */
    fun entregar(agoraNs: Long) {
        EGLExt.eglPresentationTimeANDROID(display, destino, agoraNs)
        if (!EGL14.eglSwapBuffers(display, destino)) falhou("eglSwapBuffers")
    }

    /** The color of what was painted and not handed over yet, at a point three quarters of the way down, in 0xRRGGBB. */
    fun ler(): Int {
        GLES20.glReadPixels(largura / 2, altura / 4, 1, 1, GLES20.GL_RGBA, GLES20.GL_UNSIGNED_BYTE, umPonto.position(0))
        fun parte(i: Int) = umPonto.get(i).toInt() and 255
        return (parte(0) shl 16) or (parte(1) shl 8) or parte(2)
    }

    private fun falhou(onde: String): Nothing = EGL14.eglGetError().let {
        throw Falha(UiText(R.string.opengl_failed, onde, it, ingles = "$onde failed: 0x%x".format(it)))
    }

    override fun close() {
        entrada.release()
        textura.release()
        EGL14.eglMakeCurrent(display, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_CONTEXT)
        if (destino != EGL14.EGL_NO_SURFACE) EGL14.eglDestroySurface(display, destino)
        EGL14.eglDestroySurface(display, nada)
        EGL14.eglDestroyContext(display, contexto)
        EGL14.eglReleaseThread()
    }

    private companion object {
        const val VERTICES = """
            attribute vec2 canto;
            uniform mat4 matriz;
            varying vec2 lugar;
            void main() {
                gl_Position = vec4(canto * 2.0 - 1.0, 0.0, 1.0);
                lugar = (matriz * vec4(canto, 0.0, 1.0)).xy;
            }"""

        // The cursor is a dot of 22 pixels of the frame, with 2 of black border, to show on a background of its own
        // color.
        // With gain, the capture has few tones, and a sky would come out in bands: each pixel becomes the average of
        // the neighbors that are within one tone of it, which smooths the sky and does not touch the outlines. A
        // color one tone away from gray is only rounding, which would leave a white background pinkish, and it
        // becomes gray.
        // The directive has to open the text: some drivers refuse it after a blank line.
        const val CORES = """#extension GL_OES_EGL_image_external : require
            precision mediump float;
            uniform samplerExternalOES imagem;
            varying highp vec2 lugar;
            uniform highp vec2 cursor;
            uniform vec3 cor;
            uniform float ganho;
            const highp vec2 tamanho = vec2(${PcSim.LARGURA}.0, ${PcSim.ALTURA}.0);
            vec3 perto(vec3 meio, highp vec2 pontos) {
                vec3 v = texture2D(imagem, lugar + pontos / tamanho).rgb;
                return mix(meio, v, step(abs(v - meio), vec3(0.006)));
            }
            vec3 luz() {
                vec3 meio = texture2D(imagem, lugar).rgb;
                if (ganho <= 1.0) return meio * ganho;
                vec3 soma = meio;
                for (int i = 0; i < 6; i++) {
                    highp float a = float(i) * 1.0472;
                    soma += perto(meio, 4.0 * vec2(cos(a), sin(a))) + perto(meio, 10.0 * vec2(cos(a + 0.5236), sin(a + 0.5236)));
                }
                vec3 v = soma / 13.0;
                float cinza = dot(v, vec3(0.299, 0.587, 0.114));
                float cores = max(max(v.r, v.g), v.b) - min(min(v.r, v.g), v.b);
                return min(mix(vec3(cinza), v, smoothstep(0.003, 0.008, cores)) * ganho, 1.0);
            }
            void main() {
                highp float d = distance(gl_FragCoord.xy, cursor);
                vec3 fundo = mix(luz(), vec3(0.0), 1.0 - smoothstep(12.5, 13.5, d));
                gl_FragColor = vec4(mix(fundo, cor, 1.0 - smoothstep(10.5, 11.5, d)), 1.0);
            }"""
    }
}
