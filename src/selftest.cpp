#include "selftest.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "application/usecases/HideMessage.h"
#include "application/usecases/RevealMessage.h"
#include "domain/Fourier.h"
#include "domain/SecretEnvelope.h"
#include "infrastructure/PathUtils.h"
#include "infrastructure/codecs/WavCodec.h"
#include "infrastructure/crypto/ChaCha20Cipher.h"
#include "infrastructure/crypto/HmacAuthenticator.h"
#include "infrastructure/crypto/IteratedHashDerivation.h"
#include "infrastructure/crypto/Sha256.h"
#include "infrastructure/crypto/SystemRandomSource.h"
#include "infrastructure/stego/AppendedBlockCarrier.h"
#include "infrastructure/stego/LsbWavCarrier.h"

namespace {

int g_failures = 0;
int g_checks = 0;

void check(bool condition, const char* what) {
    ++g_checks;
    if (!condition) ++g_failures;
    std::printf("  [%s] %s\n", condition ? " ok " : "FAIL", what);
}

void section(const char* title) {
    std::printf("\n%s\n", title);
}

std::string toHex(const uint8_t* data, size_t length) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    out.reserve(length * 2);
    for (size_t i = 0; i < length; ++i) {
        out.push_back(digits[data[i] >> 4]);
        out.push_back(digits[data[i] & 0x0f]);
    }
    return out;
}

domain::AudioBuffer makeTone(size_t frames, uint16_t channels = 1) {
    std::vector<int16_t> samples(frames * channels);
    for (size_t i = 0; i < frames; ++i) {
        const double value =
            8000.0 * std::sin(2.0 * 3.14159265358979 * 440.0 * i / 44100.0);
        for (uint16_t c = 0; c < channels; ++c) {
            samples[i * channels + c] = static_cast<int16_t>(value);
        }
    }
    return domain::AudioBuffer(std::move(samples), channels, 44100);
}

void testSha256() {
    section("SHA-256 — эталонные значения из FIPS 180-4");

    const char* abc = "abc";
    const auto first = infrastructure::Sha256::hash(
        reinterpret_cast<const uint8_t*>(abc), 3);
    check(toHex(first.data(), first.size()) ==
          "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
          "хеш строки \"abc\"");

    const auto empty = infrastructure::Sha256::hash(
        reinterpret_cast<const uint8_t*>(""), 0);
    check(toHex(empty.data(), empty.size()) ==
          "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
          "хеш пустой строки");

    const std::string edge55(55, 'a');
    const auto h55 = infrastructure::Sha256::hash(
        reinterpret_cast<const uint8_t*>(edge55.data()), edge55.size());
    check(toHex(h55.data(), h55.size()) ==
          "9f4390f8d30c2dd92ec9f095b65e2b9ae9b0a925a5258e241c9f1e910f734318",
          "граничный случай: 55 байт");

    const std::string edge56(56, 'a');
    const auto h56 = infrastructure::Sha256::hash(
        reinterpret_cast<const uint8_t*>(edge56.data()), edge56.size());
    check(toHex(h56.data(), h56.size()) ==
          "b35439a4ac6f0948b6d6f9e3c6af0f5f590ce20f1bde7090ef7970686ec6738a",
          "граничный случай: 56 байт");

    const std::string thousand(1000, 'a');
    const auto h1000 = infrastructure::Sha256::hash(
        reinterpret_cast<const uint8_t*>(thousand.data()), thousand.size());
    check(toHex(h1000.data(), h1000.size()) ==
          "41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3",
          "длинный вход: 1000 байт");
}

void testHmac() {
    section("HMAC-SHA256 — эталонные значения из RFC 4231");

    const infrastructure::HmacAuthenticator authenticator;

    const std::vector<uint8_t> key1(20, 0x0b);
    const char* data1 = "Hi There";
    const auto tag1 = authenticator.tag(key1.data(), key1.size(),
                                        reinterpret_cast<const uint8_t*>(data1), 8);
    check(toHex(tag1.data(), tag1.size()) ==
          "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7",
          "случай 1");

    const char* key2 = "Jefe";
    const char* data2 = "what do ya want for nothing?";
    const auto tag2 = authenticator.tag(reinterpret_cast<const uint8_t*>(key2), 4,
                                        reinterpret_cast<const uint8_t*>(data2), 28);
    check(toHex(tag2.data(), tag2.size()) ==
          "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843",
          "случай 2");

    const std::vector<uint8_t> longKey(131, 0xaa);
    const char* data3 = "Test Using Larger Than Block-Size Key - Hash Key First";
    const auto tag3 = authenticator.tag(longKey.data(), longKey.size(),
                                        reinterpret_cast<const uint8_t*>(data3), 54);
    check(toHex(tag3.data(), tag3.size()) ==
          "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54",
          "случай 4: ключ длиннее блока");

    check(authenticator.verify(tag1, tag1), "совпадающие отпечатки приняты");
    check(!authenticator.verify(tag1, tag2), "разные отпечатки отвергнуты");
}

void testChaCha20() {
    section("ChaCha20 — эталонное значение из RFC 8439");

    const infrastructure::ChaCha20Cipher cipher;

    std::array<uint8_t, 32> key{};
    for (int i = 0; i < 32; ++i) key[i] = static_cast<uint8_t>(i);

    std::array<uint8_t, 12> nonce{};
    nonce[7] = 0x4a;

    const char* plain =
        "Ladies and Gentlemen of the class of '99: If I could offer you "
        "only one tip for the future, sunscreen would be it.";

    std::vector<uint8_t> data(plain, plain + std::strlen(plain));
    cipher.apply(key, nonce, data);

    const std::string expected =
        "6e2e359a2568f98041ba0728dd0d6981"
        "e97e7aec1d4360c20a27afccfd9fae0b"
        "f91b65c5524733ab8f593dabcd62b357"
        "1639d624e65152ab8f530c359f0861d8"
        "07ca0dbf500d6a6156a38e088a22b65e"
        "52bc514d16ccf806818ce91ab7793736"
        "5af90bbf74a35be6b40b8eedf2785e42"
        "874d";

    check(data.size() == 114, "длина шифротекста совпадает с эталоном");
    check(toHex(data.data(), data.size()) == expected,
          "шифротекст совпадает с эталоном байт в байт");

    cipher.apply(key, nonce, data);
    check(std::string(data.begin(), data.end()) == plain,
          "повторное применение возвращает исходный текст");
}

void testKeyDerivation() {
    section("Выработка ключа из пароля");

    const infrastructure::IteratedHashDerivation derivation(1000);

    std::array<uint8_t, 16> salt{};
    for (int i = 0; i < 16; ++i) salt[i] = static_cast<uint8_t>(i);

    std::array<uint8_t, 16> otherSalt{};
    otherSalt[0] = 0xff;

    const auto a = derivation.derive("пароль", salt);
    const auto b = derivation.derive("пароль", salt);
    const auto c = derivation.derive("паролю", salt);
    const auto d = derivation.derive("пароль", otherSalt);

    check(a == b, "одинаковые пароль и соль дают одинаковый ключ");
    check(a != c, "разные пароли дают разные ключи");
    check(a != d, "разные соли дают разные ключи");
}

void testRandomSource() {
    section("Источник случайности");

    const infrastructure::SystemRandomSource random;

    std::array<uint8_t, 32> first{};
    std::array<uint8_t, 32> second{};
    check(random.fill(first.data(), first.size()), "система выдала случайные байты");
    check(random.fill(second.data(), second.size()), "и выдала их ещё раз");
    check(first != second, "два запроса дали разные значения");

    std::array<uint8_t, 32> zeroes{};
    check(first != zeroes, "результат не состоит из нулей");
}

void testFourier() {
    section("Быстрое преобразование Фурье");

    constexpr size_t kSize = 1024;
    constexpr size_t kBin = 64;

    std::vector<float> signal(kSize);
    for (size_t i = 0; i < kSize; ++i) {
        signal[i] = std::sin(2.0f * 3.14159265358979f * kBin * i / kSize);
    }

    const std::vector<float> spectrum = domain::Fourier::magnitudes(signal.data(), kSize);
    check(spectrum.size() == kSize / 2, "размер спектра равен половине окна");

    size_t peak = 0;
    for (size_t i = 1; i < spectrum.size(); ++i) {
        if (spectrum[i] > spectrum[peak]) peak = i;
    }
    check(peak >= kBin - 2 && peak <= kBin + 2, "пик приходится на частоту синуса");

    const std::vector<float> silence(kSize, 0.0f);
    const std::vector<float> quiet = domain::Fourier::magnitudes(silence.data(), kSize);
    bool allQuiet = true;
    for (float value : quiet) {
        if (value > 0.01f) allQuiet = false;
    }
    check(allQuiet, "на тишине спектр пустой");

    check(domain::Fourier::magnitudes(signal.data(), 1000).empty(),
          "размер не степень двойки отвергнут");
}

void testPathUtils() {
    section("Разбор путей");

    check(infrastructure::lowerExtension(L"C:\\звук\\Трек.MP3") == L".mp3",
          "расширение приводится к нижнему регистру");
    check(infrastructure::lowerExtension(L"трек") == L"",
          "файл без расширения");
    check(infrastructure::lowerExtension(L"C:\\папка.старая\\трек") == L"",
          "точка в имени папки не считается расширением");
    check(infrastructure::fileNameOf(L"C:\\звук\\трек.wav") == L"трек.wav",
          "имя файла отделяется от пути");
    check(infrastructure::fileNameOf(L"C:/звук/трек.wav") == L"трек.wav",
          "прямой слеш тоже разделитель");
    check(infrastructure::withoutExtension(L"трек.wav") == L"трек",
          "расширение отбрасывается");
    check(infrastructure::hasExtension(L"a.MP3", { L".mp3", L".wav" }),
          "проверка по списку расширений");
}

void testEnvelope() {
    section("Конверт сообщения");

    domain::SecretEnvelope envelope;
    envelope.salt.fill(0x11);
    envelope.nonce.fill(0x22);
    envelope.tag.fill(0x33);
    envelope.ciphertext = { 1, 2, 3, 4, 5 };

    const std::vector<uint8_t> raw = envelope.serialize();
    check(raw.size() == domain::SecretEnvelope::kHeaderSize + 5, "размер совпадает");

    domain::SecretEnvelope parsed;
    check(domain::SecretEnvelope::parse(raw, parsed), "конверт разобран");
    check(parsed.salt == envelope.salt, "соль восстановлена");
    check(parsed.nonce == envelope.nonce, "нонс восстановлен");
    check(parsed.tag == envelope.tag, "отпечаток восстановлен");
    check(parsed.ciphertext == envelope.ciphertext, "шифротекст восстановлен");

    std::vector<uint8_t> broken = raw;
    broken[0] = 'X';
    domain::SecretEnvelope ignored;
    check(!domain::SecretEnvelope::parse(broken, ignored), "чужая метка отвергнута");

    std::vector<uint8_t> truncated(raw.begin(), raw.begin() + 10);
    check(!domain::SecretEnvelope::parse(truncated, ignored), "обрезанный конверт отвергнут");
}

void testWavRoundTrip() {
    section("Чтение и запись WAV");

    const infrastructure::WavCodec codec;
    const domain::AudioBuffer original = makeTone(44100, 2);
    const std::wstring path = L"selftest_tone.wav";

    const domain::Status saved = codec.encode(path, original);
    check(saved.isOk(), "файл сохранён");

    const auto loaded = codec.decode(path);
    check(loaded.isOk(), "файл прочитан обратно");

    if (loaded) {
        check(loaded.value().channels() == original.channels(), "число каналов совпало");
        check(loaded.value().sampleRate() == original.sampleRate(), "частота совпала");
        check(loaded.value().samples() == original.samples(), "сэмплы совпали байт в байт");
    } else {
        std::printf("       причина: %s\n", loaded.error().c_str());
    }

    _wremove(path.c_str());
}

struct StegoFixture {
    infrastructure::WavCodec wavCodec;
    infrastructure::SystemRandomSource random;
    infrastructure::IteratedHashDerivation derivation{ 1000 };
    infrastructure::ChaCha20Cipher cipher;
    infrastructure::HmacAuthenticator authenticator;
    infrastructure::LsbWavCarrier wavCarrier{ wavCodec, wavCodec };
    infrastructure::AppendedBlockCarrier blockCarrier;

    std::vector<const application::ISecretCarrier*> carriers() {
        return { &wavCarrier, &blockCarrier };
    }

    application::HideMessage hide() {
        return application::HideMessage(random, derivation, cipher, authenticator,
                                        carriers());
    }
    application::RevealMessage reveal() {
        return application::RevealMessage(derivation, cipher, authenticator, carriers());
    }
};

void testWavSteganography() {
    section("Тайник в младших битах WAV");

    StegoFixture fixture;
    const std::wstring source = L"selftest_source.wav";
    const std::wstring result = L"selftest_secret.wav";

    const domain::AudioBuffer tone = makeTone(44100 * 2);
    fixture.wavCodec.encode(source, tone);

    const std::string secret = "Привет! Это сообщение спрятано внутри звуковой волны.";
    const std::string password = "очень секретный пароль";

    auto hide = fixture.hide();
    auto reveal = fixture.reveal();

    const auto hidden = hide.execute(source, result,
                                     domain::SecretMessage(secret, password));
    check(hidden.isOk(), "сообщение спрятано");
    if (!hidden) {
        std::printf("       причина: %s\n", hidden.error().c_str());
    } else {
        check(hidden.value().concealment == application::Concealment::Inaudible,
              "способ помечен как неслышимый");
    }

    const auto before = fixture.wavCodec.decode(source);
    const auto after = fixture.wavCodec.decode(result);
    check(before.isOk() && after.isOk(), "оба файла читаются");

    if (before && after) {
        int maxDifference = 0;
        const auto& a = before.value().samples();
        const auto& b = after.value().samples();
        check(a.size() == b.size(), "длина не изменилась");
        for (size_t i = 0; i < a.size() && i < b.size(); ++i) {
            maxDifference = (std::max)(maxDifference, std::abs(int(a[i]) - int(b[i])));
        }
        check(maxDifference <= 1, "сэмплы изменились не больше чем на единицу");
    }

    const auto recovered = reveal.execute(result, password);
    check(recovered.isOk(), "сообщение извлечено");
    if (recovered) {
        check(recovered.value() == secret, "текст совпал с исходным");
    } else {
        std::printf("       причина: %s\n", recovered.error().c_str());
    }

    check(!reveal.execute(result, "неправильный пароль").isOk(),
          "неверный пароль отвергнут");
    check(!reveal.execute(source, password).isOk(),
          "в чистом файле ничего не найдено");

    const std::wstring tiny = L"selftest_tiny.wav";
    fixture.wavCodec.encode(tiny, makeTone(500));
    check(!hide.execute(tiny, L"selftest_tiny_out.wav",
                        domain::SecretMessage(std::string(5000, 'x'), password)).isOk(),
          "слишком длинное сообщение отклонено");

    _wremove(source.c_str());
    _wremove(result.c_str());
    _wremove(tiny.c_str());
    _wremove(L"selftest_tiny_out.wav");
}

void testCompressedSteganography() {
    section("Тайник блоком в конце файла (MP3 и подобные)");

    StegoFixture fixture;
    const std::wstring source = L"selftest_track.mp3";
    const std::wstring result = L"selftest_track_secret.mp3";
    const std::wstring second = L"selftest_track_secret2.mp3";

    {
        FILE* file = nullptr;
        _wfopen_s(&file, source.c_str(), L"wb");
        if (file) {
            const std::vector<uint8_t> filler(60000, 0x5a);
            std::fwrite(filler.data(), 1, filler.size(), file);
            std::fclose(file);
        }
    }

    const std::string secret = "Сообщение в сжатом формате";
    const std::string password = "пароль";

    auto hide = fixture.hide();
    auto reveal = fixture.reveal();

    const auto hidden = hide.execute(source, result,
                                     domain::SecretMessage(secret, password));
    check(hidden.isOk(), "сообщение спрятано");
    if (hidden) {
        check(hidden.value().concealment == application::Concealment::Container,
              "способ честно помечен как контейнерный");
    } else {
        std::printf("       причина: %s\n", hidden.error().c_str());
    }

    const auto recovered = reveal.execute(result, password);
    check(recovered.isOk(), "сообщение извлечено");
    if (recovered) {
        check(recovered.value() == secret, "текст совпал с исходным");
    }

    check(!reveal.execute(result, "не тот").isOk(), "неверный пароль отвергнут");
    check(!reveal.execute(source, password).isOk(), "в чистом файле ничего не найдено");

    const auto again = hide.execute(result, second,
                                    domain::SecretMessage("Второе сообщение", password));
    check(again.isOk(), "повторное прятание прошло");

    const auto secondRead = reveal.execute(second, password);
    check(secondRead.isOk() && secondRead.value() == "Второе сообщение",
          "читается именно новое сообщение");

    auto fileSize = [](const std::wstring& path) -> long long {
        FILE* file = nullptr;
        _wfopen_s(&file, path.c_str(), L"rb");
        if (!file) return -1;
        _fseeki64(file, 0, SEEK_END);
        const long long size = _ftelli64(file);
        std::fclose(file);
        return size;
    };
    check(fileSize(second) < fileSize(result) + 200,
          "прежний блок заменён, а не добавлен вторым");

    _wremove(source.c_str());
    _wremove(result.c_str());
    _wremove(second.c_str());
}

}

int runSelfTest() {
    g_failures = 0;
    g_checks = 0;

    std::printf("WaveCrypt — самопроверка\n");

    testSha256();
    testHmac();
    testChaCha20();
    testKeyDerivation();
    testRandomSource();
    testFourier();
    testPathUtils();
    testEnvelope();
    testWavRoundTrip();
    testWavSteganography();
    testCompressedSteganography();

    std::printf("\n");
    if (g_failures == 0) {
        std::printf("Все проверки пройдены: %d из %d.\n", g_checks, g_checks);
    } else {
        std::printf("Провалено %d проверок из %d.\n", g_failures, g_checks);
    }
    return g_failures == 0 ? 0 : 1;
}
