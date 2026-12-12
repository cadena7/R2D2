$scriptPath = Join-Path $PSScriptRoot 'movimientos.py'
if (Get-Command py -ErrorAction SilentlyContinue) {
    & py -3 -B $scriptPath
} elseif (Get-Command python -ErrorAction SilentlyContinue) {
    & python -B $scriptPath
} else {
    throw 'Se requiere Python 3 (py o python).'
}
exit $LASTEXITCODE
