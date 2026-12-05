#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>

#include <cstdio>
#include <string>

#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

#include "composition/CompositionRoot.h"
#include "infrastructure/PathUtils.h"
#include "presentation/MainWindow.h"
#include "presentation/Theme.h"
#include "selftest.h"

namespace {

std::string toUtf8(const std::wstring& text) {
    if (text.empty()) return {};
    const int length = WideCharToMultiByte(CP_UTF8, 0, text.c_str(),
                                           static_cast<int>(text.size()),
                                           nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()),
                        out.data(), length, nullptr, nullptr);
    return out;
}

void attachConsole() {
    const HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    const bool haveOutput = (output != nullptr && output != INVALID_HANDLE_VALUE);

    AttachConsole(ATTACH_PARENT_PROCESS);

    if (!haveOutput) {
        FILE* stream = nullptr;
        freopen_s(&stream, "CONOUT$", "w", stdout);
        freopen_s(&stream, "CONOUT$", "w", stderr);
    }

    SetConsoleOutputCP(CP_UTF8);
    std::printf("\n");
}

void printUsage() {
    std::printf(
        "WaveCrypt — визуализатор звука с режимом криптографии\n"
        "\n"
        "  WaveCrypt.exe\n"
        "      Открыть окно. Файл можно перетащить мышью.\n"
        "\n"
        "  WaveCrypt.exe hide <исходный> <результат> <пароль> <сообщение>\n"
        "      Зашифровать сообщение и спрятать его в копию файла.\n"
        "\n"
        "  WaveCrypt.exe reveal <файл> <пароль>\n"
        "      Достать и расшифровать спрятанное сообщение.\n"
        "\n"
        "  WaveCrypt.exe --selftest\n"
        "      Прогнать проверки на эталонных векторах из стандартов.\n"
        "\n"
        "Форматы:\n"
        "  WAV  — сообщение прячется в младших битах сэмплов, на слух не определить\n"
        "  MP3, M4A, AAC, WMA, FLAC — сообщение кладётся блоком в конец файла:\n"
        "         звук не меняется, но сам блок виден тому, кто откроет файл\n"
        "\n"
        "Пересжатие уничтожает спрятанное. Не конвертируй результат.\n");
}

composition::CompositionRoot makeRoot() {
    return composition::CompositionRoot(
        static_cast<size_t>(presentation::Theme::kFftSize),
        static_cast<size_t>(presentation::Theme::kBandCount));
}

int commandHide(int argc, wchar_t** argv) {
    if (argc < 6) {
        std::printf("Недостаточно аргументов.\n\n");
        printUsage();
        return 2;
    }

    const std::wstring source = argv[2];
    const std::wstring destination = argv[3];
    const std::string password = toUtf8(argv[4]);

    std::wstring message = argv[5];
    for (int i = 6; i < argc; ++i) {
        message += L" ";
        message += argv[i];
    }

    auto root = makeRoot();
    const domain::SecretMessage secret(toUtf8(message), password);
    const auto result = root.hideMessage().execute(source, destination, secret);

    if (!result) {
        std::printf("Ошибка: %s\n", result.error().c_str());
        return 1;
    }

    const application::HideReport& report = result.value();
    std::printf("Готово. Спрятано %zu байт из %zu доступных.\n",
                report.messageBytes, report.capacityBytes);
    std::printf("Способ: %s\n", toUtf8(report.carrierDescription).c_str());

    if (report.concealment == application::Concealment::Container) {
        std::printf("\nВнимание: для этого формата сообщение лежит отдельным блоком\n"
                    "в конце файла. Содержимое зашифровано, но наличие блока заметно.\n");
    }
    return 0;
}

int commandReveal(int argc, wchar_t** argv) {
    if (argc < 4) {
        std::printf("Недостаточно аргументов.\n\n");
        printUsage();
        return 2;
    }

    auto root = makeRoot();
    const auto result = root.revealMessage().execute(argv[2], toUtf8(argv[3]));

    if (!result) {
        std::printf("Ошибка: %s\n", result.error().c_str());
        return 1;
    }

    std::printf("Сообщение:\n%s\n", result.value().c_str());
    return 0;
}

int runWindow(HINSTANCE instance, const std::wstring& initialFile) {
    auto root = makeRoot();
    presentation::MainWindow window(root);

    if (!window.create(instance)) {
        return 1;
    }
    window.show(SW_SHOW);

    if (!initialFile.empty()) {
        window.openPath(initialFile);
    }

    return window.runMessageLoop();
}

}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int) {
    INITCOMMONCONTROLSEX controls{ sizeof(INITCOMMONCONTROLSEX), ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&controls);

    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return 1;

    if (argc == 2 && argv[1][0] != L'-' &&
        GetFileAttributesW(argv[1]) != INVALID_FILE_ATTRIBUTES) {
        const std::wstring path = argv[1];
        LocalFree(argv);
        return runWindow(instance, path);
    }

    if (argc >= 2) {
        attachConsole();

        const std::wstring command = argv[1];
        int result;

        if (command == L"--selftest") {
            result = runSelfTest();
        } else if (command == L"hide") {
            result = commandHide(argc, argv);
        } else if (command == L"reveal") {
            result = commandReveal(argc, argv);
        } else {
            printUsage();
            result = (command == L"--help" || command == L"-h" || command == L"/?") ? 0 : 2;
        }

        LocalFree(argv);
        return result;
    }

    LocalFree(argv);
    return runWindow(instance, L"");
}
