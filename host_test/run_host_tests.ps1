# Build and run the host-side tests with any C11 compiler (gcc/clang on PATH).
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$outDir = Join-Path $root 'build_host'
New-Item -ItemType Directory -Force -Path $outDir | Out-Null

$sources = @(
    (Join-Path $root 'components\oled_ssd1306\src\oled_transport.c'),
    (Join-Path $root 'components\oled_ssd1306\src\oled_panel.c'),
    (Join-Path $root 'components\oled_ssd1306\src\oled_display.c'),
    (Join-Path $root 'components\oled_ssd1306\src\oled_gfx.c'),
    (Join-Path $root 'components\oled_ssd1306\src\oled_text.c'),
    (Join-Path $root 'components\oled_ssd1306\src\oled_ssd1306.c'),
    (Join-Path $root 'components\oled_ssd1306\fonts\oled_font_data.c'),
    (Join-Path $root 'host_test\sim_transport.c'),
    (Join-Path $root 'host_test\test_oled.c')
)

$exe = Join-Path $outDir 'test_oled.exe'
& gcc -std=c11 -Wall -Wextra -Werror -O2 `
    -I (Join-Path $root 'components\oled_ssd1306\include') `
    -I (Join-Path $root 'components\oled_ssd1306\src') `
    -I (Join-Path $root 'host_test') `
    @sources -lm -o $exe
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}
& $exe
exit $LASTEXITCODE
