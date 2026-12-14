#include "BlobOutputStream.h"

#include <cassert>
#include <span>
#include <string>

BlobOutputStream::BlobOutputStream(Blob *target, std::string_view displayPath) {
    open(target, displayPath);
}

BlobOutputStream::~BlobOutputStream() {
    destroy();
}

void BlobOutputStream::open(Blob *target, std::string_view displayPath) {
    assert(target);
    std::string path(displayPath); // close() can clear what displayPath points into, e.g. this stream's own path.
    close();
    _target = target;
    base_type::open({}, path);
}

void BlobOutputStream::_overflow(Buffer *buffer, const void *data, size_t size) {
    size_t head = buffer->write(data, buffer->remaining());
    data = static_cast<const char *>(data) + head;
    size -= head;
    *buffer = _scratchpad.next(size);
    buffer->write(data, size);
}

void BlobOutputStream::_flush(Buffer *buffer) {
    std::span<char> tail;
    *_target = _scratchpad.share(position(), &tail).withDisplayPath(displayPath());
    if (!tail.empty())
        *buffer = tail;
}

void BlobOutputStream::_close(Buffer *buffer, bool canThrow) {
    assert(isOpen());

    *_target = _scratchpad.finish(position()).withDisplayPath(displayPath());
    _target = nullptr;

    base_type::_close(buffer, canThrow);
}
