package br.eti.serafim.gogglesutils.liveview

/** How far a session got, which is what the screen tells the user. */
enum class ViewerStage {
    CONNECTING,
    /** The goggles did not even answer. */
    NO_ANSWER,
    /** They answered, and send no video. */
    NO_VIDEO,
    /** The video arrives, and this phone does not show it. */
    NO_IMAGE,
    SHOWING,
    /** The last image is still on the screen, and no longer what the goggles see. */
    FROZEN;

    companion object {
        /** Without an answer, or a change, for this long, the user hears about it. */
        const val PATIENCE_NS = 5_000_000_000L
        private const val FROZEN_NS = 1_000_000_000L

        /**
         * By System.nanoTime: when the session began, the goggles answered, the first and the
         * last video arrived, and the last image was shown; null for what did not happen.
         */
        fun of(now: Long, began: Long, answered: Long?, firstVideo: Long?, lastVideo: Long?, lastImage: Long?): ViewerStage {
            fun recent(time: Long?) = time != null && now - time < PATIENCE_NS
            return when {
                recent(lastImage) -> if (now - lastImage!! < FROZEN_NS) SHOWING else FROZEN
                // It takes a moment from the first video to the first image.
                recent(lastVideo) -> if (recent(firstVideo)) CONNECTING else NO_IMAGE
                recent(began) -> CONNECTING
                answered != null -> NO_VIDEO
                else -> NO_ANSWER
            }
        }
    }
}
