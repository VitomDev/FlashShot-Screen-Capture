#include "core/clipboard.h"

#include "core/encode.h"

#include <cstring>

namespace flashshot {

namespace {

bool OpenClipboardWithRetry(HWND owner) {
    for (int attempt = 0; attempt < 10; ++attempt) {
        if (OpenClipboard(owner)) return true;
        Sleep(25);
    }
    return false;
}

HGLOBAL CopyToGlobal(const void* data, size_t size) {
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, size);
    if (!memory) return nullptr;
    std::memcpy(GlobalLock(memory), data, size);
    GlobalUnlock(memory);
    return memory;
}

// A bottom-up 32-bit DIB, the layout every application reads.
HGLOBAL CreateDib(const BgraImage& image) {
    const size_t rowBytes = static_cast<size_t>(image.width) * 4;
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, sizeof(BITMAPINFOHEADER) + rowBytes * image.height);
    if (!memory) return nullptr;
    auto* header = static_cast<BITMAPINFOHEADER*>(GlobalLock(memory));
    *header = {sizeof(BITMAPINFOHEADER)};
    header->biWidth = image.width;
    header->biHeight = image.height;
    header->biPlanes = 1;
    header->biBitCount = 32;
    header->biCompression = BI_RGB;
    auto* bits = reinterpret_cast<uint8_t*>(header + 1);
    for (int y = 0; y < image.height; ++y) {
        std::memcpy(bits + rowBytes * (image.height - 1 - y), &image.pixels[rowBytes * y], rowBytes);
    }
    GlobalUnlock(memory);
    return memory;
}

}  // namespace

bool SetClipboardImage(HWND owner, const BgraImage& image) {
    if (image.empty()) return false;
    HGLOBAL dib = CreateDib(image);
    if (!dib) return false;
    const std::vector<uint8_t> png = EncodePng(image);
    HGLOBAL pngMemory = png.empty() ? nullptr : CopyToGlobal(png.data(), png.size());

    if (!OpenClipboardWithRetry(owner)) {
        GlobalFree(dib);
        if (pngMemory) GlobalFree(pngMemory);
        return false;
    }
    // Without emptying it first the clipboard would keep the old owner's data.
    const bool stored = EmptyClipboard() && SetClipboardData(CF_DIB, dib) != nullptr;
    if (!stored) GlobalFree(dib);
    if (pngMemory && !SetClipboardData(RegisterClipboardFormatW(L"PNG"), pngMemory)) GlobalFree(pngMemory);
    CloseClipboard();
    return stored;
}

}  // namespace flashshot
