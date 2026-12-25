package br.eti.serafim.gogglesutils

import org.junit.Assert.assertEquals
import org.junit.Test

class LicensesTest {
    @Test
    fun `joins the lines of a paragraph, inside a quotation too`() {
        assertEquals(
            "      \"License\" shall mean the terms and conditions for use, reproduction, and distribution as defined.",
            LicensesActivity.emendar("      \"License\" shall mean the terms and conditions for use, reproduction,\n      and distribution as defined."),
        )
        assertEquals(
            "> of this software and associated documentation files (the \"Software\"), to deal in the Software\n>\n> The above",
            LicensesActivity.emendar("> of this software and associated documentation files (the \"Software\"), to deal\n> in the Software\n>\n> The above"),
        )
    }

    @Test
    fun `does not join short lines, paragraphs, items or titles`() {
        val comprida = "Redistribution and use in source and binary forms, with or without"
        for (seguinte in listOf("\n* Neither the name", "\n- https://", "\n# Title", "\n| a | b |", "\n\nTHE SOFTWARE", "\n")) {
            assertEquals(comprida + seguinte, LicensesActivity.emendar(comprida + seguinte))
        }
        val autores = "Copyright (c) 2026 Goggle 3 LiveView contributors\nCopyright (c) 2026 Another author"
        assertEquals(autores, LicensesActivity.emendar(autores))
    }
}
