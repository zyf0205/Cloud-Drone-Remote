$ErrorActionPreference = 'Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    New-Item -ItemType Directory -Force -Path build/host | Out-Null
    $includes = @('-Itests/stubs','-Isrc/control','-Isrc/include','-Isrc/core','-Isrc/bsp','-Isrc/driver')
    $sources = @('tests/test_remote.c','src/control/rc_protocol.c','src/control/remote.c')
    gcc -std=c99 -Wall -Wextra -Werror -O2 @includes @sources -o build/host/test_remote.exe
    if ($LASTEXITCODE) { throw 'Remote test compilation failed' }
    & ./build/host/test_remote.exe
    if ($LASTEXITCODE) { throw 'Remote tests failed' }
} finally {
    Pop-Location
}
