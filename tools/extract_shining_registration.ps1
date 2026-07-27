param(
    [Parameter(Mandatory = $true)]
    [string]$SourceDirectory,

    [Parameter(Mandatory = $true)]
    [string]$OutputFile
)

$ErrorActionPreference = "Stop"
$culture = [System.Globalization.CultureInfo]::InvariantCulture
$source = (Resolve-Path -LiteralPath $SourceDirectory).Path
$output = [System.IO.Path]::GetFullPath($OutputFile)
$outputDirectory = [System.IO.Path]::GetDirectoryName($output)

if ($outputDirectory) {
    New-Item -ItemType Directory -Path $outputDirectory -Force | Out-Null
}

$files = Get-ChildItem -LiteralPath $source -Filter "Project1_scan_*.rge" |
    Sort-Object { [int]([regex]::Match($_.BaseName, "(\d+)$").Value) }

if ($files.Count -eq 0) {
    throw "No se encontraron archivos RGE en $source"
}

$lines = [System.Collections.Generic.List[string]]::new()
$lines.Add("# Matrices 4x4 fila por fila: scan_id m00 m01 ... m33")
$lines.Add("# Extraidas de FIRST_TRANSFORMATION_MATRIX_BYTE en los RGE de Shining 3D.")

foreach ($file in $files) {
    $scan = [int]([regex]::Match($file.BaseName, "(\d+)$").Value)
    $data = [System.IO.File]::ReadAllBytes($file.FullName)
    $headerLength = [Math]::Min(1200, $data.Length)
    $header = [System.Text.Encoding]::ASCII.GetString($data, 0, $headerLength)
    $match = [regex]::Match($header, "FIRST_TRANSFORMATION_MATRIX_BYTE\s+(\d+)")
    if (-not $match.Success) {
        throw "No se encontró la matriz en $($file.Name)"
    }

    $offset = [int]$match.Groups[1].Value
    $values = for ($index = 0; $index -lt 16; $index++) {
        [System.BitConverter]::ToDouble($data, $offset + 8 * $index).ToString("R", $culture)
    }
    $lines.Add("$scan " + ($values -join " "))
}

[System.IO.File]::WriteAllLines($output, $lines, [System.Text.UTF8Encoding]::new($false))
Write-Host "Registro extraido: $($files.Count) matrices -> $output"
