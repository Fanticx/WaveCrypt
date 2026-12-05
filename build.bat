@echo off

setlocal
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if not exist obj mkdir obj
rc /nologo /fo obj\WaveCrypt.res WaveCrypt.rc
if errorlevel 1 exit /b 1

cl /nologo /utf-8 /std:c++17 /EHsc /W4 /O2 ^
   /DNDEBUG /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN ^
   /I src /Fo:obj\ /Fe:WaveCrypt.exe ^
   src\main.cpp ^
   src\selftest.cpp ^
   src\domain\Fourier.cpp ^
   src\domain\SecretEnvelope.cpp ^
   src\application\usecases\LoadTrack.cpp ^
   src\application\usecases\AnalyzeSpectrum.cpp ^
   src\application\usecases\HideMessage.cpp ^
   src\application\usecases\RevealMessage.cpp ^
   src\infrastructure\PathUtils.cpp ^
   src\infrastructure\crypto\Sha256.cpp ^
   src\infrastructure\crypto\HmacAuthenticator.cpp ^
   src\infrastructure\crypto\IteratedHashDerivation.cpp ^
   src\infrastructure\crypto\ChaCha20Cipher.cpp ^
   src\infrastructure\crypto\SystemRandomSource.cpp ^
   src\infrastructure\codecs\WavCodec.cpp ^
   src\infrastructure\codecs\MediaFoundationDecoder.cpp ^
   src\infrastructure\stego\LsbWavCarrier.cpp ^
   src\infrastructure\stego\AppendedBlockCarrier.cpp ^
   src\infrastructure\audio\WaveOutPlayer.cpp ^
   src\presentation\Renderer.cpp ^
   src\presentation\MainWindow.cpp ^
   src\composition\CompositionRoot.cpp ^
   obj\WaveCrypt.res ^
   /link /SUBSYSTEM:WINDOWS ^
   user32.lib gdi32.lib winmm.lib bcrypt.lib comdlg32.lib shell32.lib ^
   d2d1.lib dwrite.lib mfplat.lib mfreadwrite.lib mfuuid.lib ole32.lib comctl32.lib

if errorlevel 1 (
    echo.
    echo BUILD FAILED
    exit /b 1
)

echo.
echo Done: WaveCrypt.exe
endlocal
