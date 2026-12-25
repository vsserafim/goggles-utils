# The translations of Goggles Utils for Windows. The texts are in the code, in English, inside tr(), tr_c(),
# tr_n() and N_() (see language.h), and each language has a translations/<language>.po, in the gettext format, which can
# be edited with Poedit or with any text editor.
#
#   pwsh translations.ps1                 checks the .po against the code; exits with 1 if something is missing or left over
#   pwsh translations.ps1 -Update         adds the new texts of the code to the .po, blank, and removes the ones that are gone
#   pwsh translations.ps1 -Generate FILE  writes translation_tables.h; build.ps1 is what calls it. What is missing
#                                         comes out in English, with a warning; a mismatched %s, which would crash
#                                         the program, stops everything
# The messages and the names of the parameters are in English: a translator may not read Portuguese.
param([Alias('Update')][switch]$Atualizar, [Alias('Generate')][string]$Gerar)
$ErrorActionPreference = 'Stop'
$aqui = $PSScriptRoot

# In the order of the list in the window. English is the one in the code, and has no .po.
$linguas = @(
    @{ Po = 'pt_BR'; Codigo = 'pt-BR'; Nome = 'Português (Brasil)'; Formas = 2; Regra = 'plural_do_zero'; Plural = 'nplurals=2; plural=(n > 1);' }
    @{ Po = 'es'; Codigo = 'es'; Nome = 'Español'; Formas = 2; Regra = 'plural_de_um'; Plural = 'nplurals=2; plural=(n != 1);' }
    @{ Po = 'fr'; Codigo = 'fr'; Nome = 'Français'; Formas = 2; Regra = 'plural_do_zero'; Plural = 'nplurals=2; plural=(n > 1);' }
    @{ Po = 'it'; Codigo = 'it'; Nome = 'Italiano'; Formas = 2; Regra = 'plural_de_um'; Plural = 'nplurals=2; plural=(n != 1);' }
    @{ Po = 'pl'; Codigo = 'pl'; Nome = 'Polski'; Formas = 3; Regra = 'plural_polones'; Plural = 'nplurals=3; plural=(n==1 ? 0 : n%10>=2 && n%10<=4 && (n%100<12 || n%100>14) ? 1 : 2);' }
    @{ Po = 'de'; Codigo = 'de'; Nome = 'Deutsch'; Formas = 2; Regra = 'plural_de_um'; Plural = 'nplurals=2; plural=(n != 1);' }
)
$SEPARA = [string][char]4  # between the context and the text, as in gettext

# --- The texts of the code -------------------------------------------------------------------
# They stay as written, with the escapes: \n, \" and \\ are written the same way in C++ and in the .po.

$LITERAIS = '(?:L?"(?:[^"\\\r\n]|\\.)*"\s*)+'
$CHAMADA = [regex]::new("(?<![\w.>])(?<f>tr|tr_n|tr_c|N_)\(\s*(?<a>$LITERAIS)(?:,\s*(?<b>$LITERAIS))?")

# In the order of the code, and "Recording" is not "recording": the [ordered]@{} of PowerShell mixes them up.
function New-Tabela { [System.Collections.Specialized.OrderedDictionary]::new([StringComparer]::Ordinal) }
$ESCAPE_RUIM = '(?<!\\)(?:\\\\)*\\[^n"\\]'

function Join-Literais([string]$s) { -join ([regex]::Matches($s, 'L?"((?:[^"\\\r\n]|\\.)*)"') | ForEach-Object { $_.Groups[1].Value }) }

function Read-Codigo {
    $textos = New-Tabela
    $erros = [System.Collections.Generic.List[string]]::new()
    foreach ($arquivo in Get-ChildItem $aqui -File | Where-Object { $_.Extension -in '.cpp', '.h' -and $_.Name -ne 'language.h' } | Sort-Object Name) {
        $fonte = Get-Content $arquivo.FullName -Raw
        foreach ($m in $CHAMADA.Matches($fonte)) {
            $a = Join-Literais $m.Groups['a'].Value
            $b = if ($m.Groups['b'].Success) { Join-Literais $m.Groups['b'].Value } else { $null }
            $contexto = $plural = $null
            $texto = $a
            if ($m.Groups['f'].Value -eq 'tr_c') { $contexto = $a; $texto = $b }
            if ($m.Groups['f'].Value -eq 'tr_n') { $plural = $b }
            $linha = ($fonte.Substring(0, $m.Index) -split "`n").Count
            if (-not $texto) { $erros.Add("$($arquivo.Name):${linha}: empty text"); continue }
            if ("$texto$plural" -match $ESCAPE_RUIM) { $erros.Add("$($arquivo.Name):${linha}: only the escapes \n, \`" and \\ can go to the .po") }
            # The note to the translator, in a comment with "i18n:", on the line of the call or on the one above.
            $antes = $fonte.LastIndexOf("`n", [Math]::Max(0, $m.Index - 1))
            $de = if ($antes -gt 0) { $fonte.LastIndexOf("`n", $antes - 1) + 1 } else { 0 }
            $ate = $fonte.IndexOf("`n", $m.Index)
            $recado = [regex]::Match($fonte.Substring($de, ($ate -lt 0 ? $fonte.Length : $ate) - $de), 'i18n:\s*(.*?)\s*(?:\*/|[\r\n]|$)').Groups[1].Value
            $chave = if ($contexto) { $contexto + $SEPARA + $texto } else { $texto }
            if (-not $textos.Contains($chave)) {
                $textos[$chave] = @{ Contexto = $contexto; Texto = $texto; Plural = $plural; Onde = [System.Collections.Generic.List[string]]::new(); Recados = [System.Collections.Generic.List[string]]::new() }
            }
            $t = $textos[$chave]
            if ($plural -and $t.Plural -and $plural -cne $t.Plural) { $erros.Add("$($arquivo.Name):${linha}: same singular with another plural: $texto") }
            if ($plural) { $t.Plural = $plural }
            if ($arquivo.Name -notin $t.Onde) { $t.Onde.Add($arquivo.Name) }
            if ($recado -and $recado -notin $t.Recados) { $t.Recados.Add($recado) }
        }
    }
    if ($erros.Count) { throw "problems in the source strings:`n$($erros -join "`n")" }
    $textos
}

# --- The .po files ---------------------------------------------------------------------------

function Read-Po([string]$caminho) {
    $entradas = New-Tabela
    if (-not (Test-Path $caminho)) { return $entradas }
    $e = $null; $campo = $null
    $guardar = {
        if ($e -and $e.Texto) { $entradas[($e.Contexto ? $e.Contexto + $SEPARA : '') + $e.Texto] = $e }
    }
    $n = 0
    foreach ($linha in Get-Content $caminho) {
        $n++
        if ($linha -match '^#~' -or $linha -match '^\s*$') { continue }
        if ($linha -match '^#') {
            if ($campo) { . $guardar; $e = $null; $campo = $null }
            $e ??= @{ Contexto = ''; Texto = ''; Plural = ''; Formas = @{}; Duvida = $false; Notas = @() }
            if ($linha -match '^#,.*\bfuzzy\b') { $e.Duvida = $true }
            if ($linha -match '^#( |$)') { $e.Notas += $linha }
            continue
        }
        if ($linha -match '^(msgctxt|msgid|msgid_plural|msgstr(?:\[(\d)\])?)\s+"((?:[^"\\]|\\.)*)"\s*$') {
            $qual = $Matches[1]; $forma = $Matches[2]; $valor = $Matches[3]
            if (($qual -eq 'msgctxt' -or $qual -eq 'msgid') -and $campo -like 'msgstr*') { . $guardar; $e = $null }
            $e ??= @{ Contexto = ''; Texto = ''; Plural = ''; Formas = @{}; Duvida = $false; Notas = @() }
            $campo = $qual
        } elseif ($linha -match '^\s*"((?:[^"\\]|\\.)*)"\s*$' -and $campo) {
            $valor = $Matches[1]
        } else {
            throw "$(Split-Path $caminho -Leaf):${n}: not a .po line: $linha"
        }
        switch -Wildcard ($campo) {
            'msgctxt' { $e.Contexto += $valor }
            'msgid' { $e.Texto += $valor }
            'msgid_plural' { $e.Plural += $valor }
            'msgstr*' { $f = $campo -match '\[(\d)\]' ? [int]$Matches[1] : 0; $e.Formas[$f] = [string]$e.Formas[$f] + $valor }
        }
    }
    . $guardar
    $entradas
}

# Breaks after each \n, like gettext, so that the diff of a long text is readable.
function Format-Campo([string]$nome, [string]$valor) {
    $partes = @([regex]::Split($valor, '(?<=(?<!\\)(?:\\\\)*\\n)(?=.)'))
    if ($partes.Count -le 1) { return "$nome `"$valor`"" }
    @("$nome `"`"") + ($partes | ForEach-Object { "`"$_`"" })
}

function Write-Po([string]$caminho, $codigo, $antes, $lingua) {
    $l = [System.Collections.Generic.List[string]]::new()
    $l.AddRange([string[]]@("# Goggles Utils for Windows: $($lingua ? $lingua.Nome : 'the template for a new language')", '# New strings from the source code come in with: pwsh windows/translations.ps1 -Update', 'msgid ""', 'msgstr ""',
            '"Project-Id-Version: goggles-utils\n"', "`"Language: $($lingua ? $lingua.Po : '')\n`"", '"MIME-Version: 1.0\n"', '"Content-Type: text/plain; charset=UTF-8\n"',
            '"Content-Transfer-Encoding: 8bit\n"', "`"Plural-Forms: $($lingua ? $lingua.Plural : 'nplurals=INTEGER; plural=EXPRESSION;')\n`""))
    foreach ($chave in $codigo.Keys) {
        $t = $codigo[$chave]
        $velha = $antes ? $antes[$chave] : $null
        $l.Add('')
        if ($velha) { $velha.Notas | ForEach-Object { $l.Add($_) } }
        $t.Recados | ForEach-Object { $l.Add("#. $_") }
        $l.Add("#: $($t.Onde -join ' ')")
        $marcas = @(if ($velha -and $velha.Duvida) { 'fuzzy' }; if ("$($t.Texto)$($t.Plural)" -match '%[^% ]') { 'c-format' })
        if ($marcas) { $l.Add("#, $($marcas -join ', ')") }
        if ($t.Contexto) { $l.AddRange([string[]](Format-Campo 'msgctxt' $t.Contexto)) }
        $l.AddRange([string[]](Format-Campo 'msgid' $t.Texto))
        if ($t.Plural) {
            $l.AddRange([string[]](Format-Campo 'msgid_plural' $t.Plural))
            for ($f = 0; $f -lt ($lingua ? $lingua.Formas : 2); $f++) { $l.AddRange([string[]](Format-Campo "msgstr[$f]" ($velha ? [string]$velha.Formas[$f] : ''))) }
        } else {
            $l.AddRange([string[]](Format-Campo 'msgstr' ($velha ? [string]$velha.Formas[0] : '')))
        }
    }
    [IO.File]::WriteAllText($caminho, ($l -join "`n") + "`n")
}

# --- The check -------------------------------------------------------------------------------

# The values that the text receives, with the place of each one: "%s %d" and "%2$d %1$s" ask for the same ones.
function Get-Valores([string]$s) {
    $i = 0
    $achados = [regex]::Matches($s, '%(?:%|(?:(\d+)\$)?[-+ #0]*(?:\*|\d+)?(?:\.(?:\*|\d+))?(hh|h|ll|l|z|j|t|I64)?([a-zA-Z]))') | Where-Object { $_.Value -ne '%%' }
    $com = @($achados | Where-Object { $_.Groups[1].Success }).Count
    if ($com -and $com -ne @($achados).Count) { return 'mix of %1$s and %s' }
    (@($achados | ForEach-Object { $i++; $lugar = $_.Groups[1].Success ? [int]$_.Groups[1].Value : $i; '{0}{1}{2}' -f $lugar, $_.Groups[2].Value, $_.Groups[3].Value }) | Sort-Object -Unique) -join ' '
}

function Get-Problemas($codigo, $po, $lingua) {
    $faltam = [System.Collections.Generic.List[string]]::new(); $graves = [System.Collections.Generic.List[string]]::new()
    foreach ($chave in $codigo.Keys) {
        $t = $codigo[$chave]; $e = $po[$chave]
        $formas = $t.Plural ? $lingua.Formas : 1
        for ($f = 0; $f -lt $formas; $f++) {
            $trad = $e ? [string]$e.Formas[$f] : ''
            if (-not $trad -or $e.Duvida) { $faltam.Add($chave); break }
            $original = $f -and $t.Plural ? $t.Plural : $t.Texto
            if ((Get-Valores $trad) -cne (Get-Valores $original)) { $graves.Add("the values do not match: `"$original`" and `"$trad`"") }
            if ($trad -match $ESCAPE_RUIM) { $graves.Add("only the escapes \n, \`" and \\ are allowed: `"$trad`"") }
            if ($trad.StartsWith('\n') -ne $original.StartsWith('\n') -or $trad.EndsWith('\n') -ne $original.EndsWith('\n')) { $graves.Add("the \n at the start or at the end does not match: `"$trad`"") }
            if ($trad -match '^\s|\s$' -and $original -notmatch '^\s|\s$') { $graves.Add("extra space at the start or at the end: `"$trad`"") }
        }
    }
    @{ Faltam = $faltam; Graves = $graves; Sobram = @($po.Keys | Where-Object { -not $codigo.Contains($_) }) }
}

# --------------------------------------------------------------------------------------------

$pasta = Join-Path $aqui 'translations'
$codigo = Read-Codigo

if ($Atualizar) {
    New-Item -ItemType Directory -Force $pasta | Out-Null
    Write-Po (Join-Path $pasta 'goggles-utils.pot') $codigo $null $null
    foreach ($l in $linguas) {
        $caminho = Join-Path $pasta "$($l.Po).po"
        Write-Po $caminho $codigo (Read-Po $caminho) $l
    }
}

$ruins = 0
$cpp = [System.Collections.Generic.List[string]]::new()
$cpp.AddRange([string[]]@('// Written by translations.ps1 from translations/*.po: do not edit.', '#pragma once', 'namespace idioma {'))
$lista = @('    {"en", L"English", ''.'', plural_de_um, nullptr, 0},')
foreach ($l in $linguas) {
    $po = Read-Po (Join-Path $pasta "$($l.Po).po")
    $p = Get-Problemas $codigo $po $l
    foreach ($g in $p.Graves) { Write-Host "$($l.Po).po: $g" -ForegroundColor Red }
    if (-not $Gerar) {
        foreach ($f in $p.Faltam) { Write-Host "$($l.Po).po: missing `"$($f -replace $SEPARA, ' | ')`"" }
        foreach ($s in $p.Sobram) { Write-Host "$($l.Po).po: leftover `"$($s -replace $SEPARA, ' | ')`", no longer in the source" }
        $ruins += $p.Faltam.Count + $p.Sobram.Count
    } elseif ($p.Faltam.Count) {
        Write-Warning "$($l.Po).po: $($p.Faltam.Count) strings without a translation, shown in English"
    }
    if ($p.Graves.Count -and $Gerar) { throw "$($l.Po).po has $($p.Graves.Count) errors" }
    $ruins += $p.Graves.Count
    $sem = [System.Collections.Generic.HashSet[string]]::new([string[]]@($p.Faltam))
    $linhas = foreach ($chave in $codigo.Keys) {
        $t = $codigo[$chave]
        if ($sem.Contains($chave)) { continue }
        $formas = for ($f = 0; $f -lt ($t.Plural ? $l.Formas : 1); $f++) { "`"$($po[$chave].Formas[$f])`"" }
        $contexto = $t.Contexto ? '"{0}\004" ' -f $t.Contexto : ''
        '    {{{0}"{1}", {{{2}}}}},' -f $contexto, $t.Texto, ($formas -join ', ')
    }
    if ($linhas) {
        $cpp.Add("inline const Traducao DE_$($l.Po)[] = {")
        $cpp.AddRange([string[]]$linhas)
        $cpp.Add('};')
        $lista += "    {`"$($l.Codigo)`", L`"$($l.Nome)`", ',', $($l.Regra), DE_$($l.Po), std::size(DE_$($l.Po))},"
    } else {
        $lista += "    {`"$($l.Codigo)`", L`"$($l.Nome)`", ',', $($l.Regra), nullptr, 0},"
    }
}
$cpp.AddRange([string[]](@('inline const Lingua LINGUAS[] = {') + $lista + @('};', '}  // namespace idioma')))

if ($Gerar) {
    [IO.File]::WriteAllText($Gerar, ($cpp -join "`n") + "`n")
} else {
    Write-Host "$($codigo.Count) strings in the source, $($linguas.Count) languages besides English, $ruins problems"
    exit [int]($ruins -gt 0)
}
