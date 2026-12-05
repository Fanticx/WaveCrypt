#include "infrastructure/codecs/WavCodec.h"

#include <cstdio>
#include <cstring>

#include "infrastructure/PathUtils.h"

namespace infrastructure {
namespace {

struct ChunkHeader {
    char id[4];
    uint32_t size;
};

constexpr uint16_t kFormatPcm = 1;
constexpr uint16_t kFormatExtensible = 0xFFFE;
constexpr uint16_t kSupportedBits = 16;

class FileHandle {
public:
    FileHandle(const std::wstring& path, const wchar_t* mode) {
        _wfopen_s(&m_file, path.c_str(), mode);
    }
    ~FileHandle() { if (m_file) std::fclose(m_file); }

    FileHandle(const FileHandle&) = delete;
    FileHandle& operator=(const FileHandle&) = delete;

    bool valid() const { return m_file != nullptr; }
    FILE* get() const { return m_file; }

private:
    FILE* m_file = nullptr;
};

bool readExact(FILE* file, void* destination, size_t bytes) {
    return std::fread(destination, 1, bytes, file) == bytes;
}

bool idEquals(const char id[4], const char* expected) {
    return std::memcmp(id, expected, 4) == 0;
}

}

bool WavCodec::hasWavExtension(const std::wstring& path) {
    return lowerExtension(path) == L".wav";
}

bool WavCodec::canDecode(const std::wstring& path) const {
    return hasWavExtension(path);
}

domain::Result<domain::AudioBuffer> WavCodec::decode(const std::wstring& path) const {
    using Res = domain::Result<domain::AudioBuffer>;

    FileHandle file(path, L"rb");
    if (!file.valid()) {
        return Res::fail("Не удалось открыть файл");
    }

    char riff[4]{}, wave[4]{};
    uint32_t riffSize = 0;
    if (!readExact(file.get(), riff, 4) || !readExact(file.get(), &riffSize, 4) ||
        !readExact(file.get(), wave, 4)) {
        return Res::fail("Файл слишком короткий, это не WAV");
    }
    if (!idEquals(riff, "RIFF") || !idEquals(wave, "WAVE")) {
        return Res::fail("Это не WAV-файл: нет заголовка RIFF/WAVE");
    }

    bool haveFormat = false;
    uint16_t audioFormat = 0;
    uint16_t bitsPerSample = 0;
    uint16_t channels = 0;
    uint32_t sampleRate = 0;

    for (;;) {
        ChunkHeader chunk{};
        if (!readExact(file.get(), chunk.id, 4) || !readExact(file.get(), &chunk.size, 4)) {
            break;
        }

        if (idEquals(chunk.id, "fmt ")) {
            if (chunk.size < 16) {
                return Res::fail("Блок описания формата повреждён");
            }
            uint16_t blockAlign = 0;
            uint32_t byteRate = 0;
            if (!readExact(file.get(), &audioFormat, 2) ||
                !readExact(file.get(), &channels, 2) ||
                !readExact(file.get(), &sampleRate, 4) ||
                !readExact(file.get(), &byteRate, 4) ||
                !readExact(file.get(), &blockAlign, 2) ||
                !readExact(file.get(), &bitsPerSample, 2)) {
                return Res::fail("Не удалось прочитать описание формата");
            }
            if (chunk.size > 16) {
                _fseeki64(file.get(), chunk.size - 16, SEEK_CUR);
            }
            haveFormat = true;

        } else if (idEquals(chunk.id, "data")) {
            if (!haveFormat) {
                return Res::fail("Блок данных идёт раньше описания формата");
            }
            if ((audioFormat != kFormatPcm && audioFormat != kFormatExtensible) ||
                bitsPerSample != kSupportedBits) {
                return Res::fail("Поддерживается только несжатый PCM 16 бит. "
                                 "Файл в другом формате — попробуй открыть его как MP3");
            }
            if (channels != 1 && channels != 2) {
                return Res::fail("Поддерживается только моно или стерео");
            }

            const size_t count = chunk.size / sizeof(int16_t);
            std::vector<int16_t> samples(count);
            if (count > 0 &&
                !readExact(file.get(), samples.data(), count * sizeof(int16_t))) {
                return Res::fail("Файл обрывается посреди звуковых данных");
            }
            return Res::ok(domain::AudioBuffer(std::move(samples), channels, sampleRate));

        } else {
            _fseeki64(file.get(), chunk.size, SEEK_CUR);
        }

        if (chunk.size & 1) {
            _fseeki64(file.get(), 1, SEEK_CUR);
        }
    }

    return Res::fail("В файле нет звуковых данных");
}

domain::Status WavCodec::encode(const std::wstring& path,
                                const domain::AudioBuffer& audio) const {
    if (audio.channels() != 1 && audio.channels() != 2) {
        return domain::Status::fail("Сохранить можно только моно или стерео");
    }
    if (audio.sampleRate() == 0) {
        return domain::Status::fail("Не задана частота дискретизации");
    }

    FileHandle file(path, L"wb");
    if (!file.valid()) {
        return domain::Status::fail("Не удалось создать файл");
    }

    const uint32_t dataBytes =
        static_cast<uint32_t>(audio.samples().size() * sizeof(int16_t));
    const uint16_t bitsPerSample = kSupportedBits;
    const uint16_t channels = audio.channels();
    const uint32_t sampleRate = audio.sampleRate();
    const uint16_t blockAlign = static_cast<uint16_t>(channels * sizeof(int16_t));
    const uint32_t byteRate = sampleRate * blockAlign;
    const uint32_t riffSize = 36 + dataBytes;
    const uint32_t formatSize = 16;
    const uint16_t audioFormat = kFormatPcm;

    bool ok = true;
    auto put = [&](const void* data, size_t bytes) {
        if (ok && std::fwrite(data, 1, bytes, file.get()) != bytes) ok = false;
    };

    put("RIFF", 4);
    put(&riffSize, 4);
    put("WAVE", 4);
    put("fmt ", 4);
    put(&formatSize, 4);
    put(&audioFormat, 2);
    put(&channels, 2);
    put(&sampleRate, 4);
    put(&byteRate, 4);
    put(&blockAlign, 2);
    put(&bitsPerSample, 2);
    put("data", 4);
    put(&dataBytes, 4);
    if (!audio.samples().empty()) {
        put(audio.samples().data(), dataBytes);
    }

    if (!ok) {
        return domain::Status::fail("Ошибка записи на диск");
    }
    return domain::Status::ok();
}

}
