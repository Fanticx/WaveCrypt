#include "infrastructure/stego/AppendedBlockCarrier.h"

#include <cstdio>
#include <cstring>

#include "infrastructure/PathUtils.h"

namespace infrastructure {
namespace {

constexpr char kStartMarker[] = "WCRT";
constexpr char kEndMarker[] = "TRCW";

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

bool readWholeFile(const std::wstring& path, std::vector<uint8_t>& out) {
    FileHandle file(path, L"rb");
    if (!file.valid()) return false;

    if (_fseeki64(file.get(), 0, SEEK_END) != 0) return false;
    const long long size = _ftelli64(file.get());
    if (size < 0) return false;
    if (_fseeki64(file.get(), 0, SEEK_SET) != 0) return false;

    out.resize(static_cast<size_t>(size));
    if (!out.empty() && std::fread(out.data(), 1, out.size(), file.get()) != out.size()) {
        return false;
    }
    return true;
}

void appendBigEndian32(std::vector<uint8_t>& out, uint32_t value) {
    out.push_back(static_cast<uint8_t>(value >> 24));
    out.push_back(static_cast<uint8_t>(value >> 16));
    out.push_back(static_cast<uint8_t>(value >> 8));
    out.push_back(static_cast<uint8_t>(value));
}

uint32_t readBigEndian32(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) |
           static_cast<uint32_t>(p[3]);
}

size_t payloadFreeSize(const std::vector<uint8_t>& data) {
    constexpr size_t overhead = AppendedBlockCarrier::kTrailerOverhead;
    if (data.size() < overhead) return data.size();

    const uint8_t* end = data.data() + data.size();
    if (std::memcmp(end - AppendedBlockCarrier::kMarkerSize, kEndMarker,
                    AppendedBlockCarrier::kMarkerSize) != 0) {
        return data.size();
    }

    const uint32_t length =
        readBigEndian32(end - AppendedBlockCarrier::kMarkerSize -
                        AppendedBlockCarrier::kLengthSize);

    const size_t blockSize = overhead + length;
    if (blockSize > data.size()) return data.size();

    const uint8_t* start = end - blockSize;
    if (std::memcmp(start, kStartMarker, AppendedBlockCarrier::kMarkerSize) != 0) {
        return data.size();
    }
    return data.size() - blockSize;
}

}

bool AppendedBlockCarrier::supports(const std::wstring& path) const {
    return hasExtension(path, { L".mp3", L".m4a", L".aac", L".wma",
                                L".flac", L".mp4" });
}

size_t AppendedBlockCarrier::capacityBytes(const std::wstring& path) const {
    FileHandle file(path, L"rb");
    if (!file.valid()) return 0;

    return kMaxPayload;
}

domain::Status AppendedBlockCarrier::embed(const std::wstring& sourcePath,
                                           const std::wstring& destinationPath,
                                           const std::vector<uint8_t>& payload) const {
    if (payload.size() > kMaxPayload) {
        return domain::Status::fail("Сообщение слишком длинное для этого способа");
    }

    std::vector<uint8_t> data;
    if (!readWholeFile(sourcePath, data)) {
        return domain::Status::fail("Не удалось прочитать исходный файл");
    }

    data.resize(payloadFreeSize(data));

    data.insert(data.end(), kStartMarker, kStartMarker + kMarkerSize);
    data.insert(data.end(), payload.begin(), payload.end());
    appendBigEndian32(data, static_cast<uint32_t>(payload.size()));
    data.insert(data.end(), kEndMarker, kEndMarker + kMarkerSize);

    FileHandle out(destinationPath, L"wb");
    if (!out.valid()) {
        return domain::Status::fail("Не удалось создать файл");
    }
    if (std::fwrite(data.data(), 1, data.size(), out.get()) != data.size()) {
        return domain::Status::fail("Ошибка записи на диск");
    }
    return domain::Status::ok();
}

domain::Result<std::vector<uint8_t>> AppendedBlockCarrier::extract(
    const std::wstring& path) const {
    using Res = domain::Result<std::vector<uint8_t>>;

    std::vector<uint8_t> data;
    if (!readWholeFile(path, data)) {
        return Res::fail("Не удалось прочитать файл");
    }
    if (data.size() < kTrailerOverhead) {
        return Res::fail("В этом файле нет спрятанного сообщения");
    }

    const uint8_t* end = data.data() + data.size();
    if (std::memcmp(end - kMarkerSize, kEndMarker, kMarkerSize) != 0) {
        return Res::fail("В этом файле нет спрятанного сообщения");
    }

    const uint32_t length = readBigEndian32(end - kMarkerSize - kLengthSize);
    const size_t blockSize = kTrailerOverhead + length;
    if (length == 0 || blockSize > data.size()) {
        return Res::fail("Блок повреждён: указана неправдоподобная длина");
    }

    const uint8_t* start = end - blockSize;
    if (std::memcmp(start, kStartMarker, kMarkerSize) != 0) {
        return Res::fail("Блок повреждён: не найдено начало");
    }

    const uint8_t* payload = start + kMarkerSize;
    return Res::ok(std::vector<uint8_t>(payload, payload + length));
}

}
