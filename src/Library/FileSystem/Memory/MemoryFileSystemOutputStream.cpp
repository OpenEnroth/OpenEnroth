#include "MemoryFileSystemOutputStream.h"

#include <cassert>
#include <utility>

#include "MemoryFileSystem.h"

namespace detail {

MemoryFileSystemOutputStream::MemoryFileSystemOutputStream(std::shared_ptr<MemoryFileData> data, std::string_view displayPath) : _data(std::move(data)) {
    assert(_data);
    assert(_data->readerCount == 0);
    assert(_data->writerCount == 0);

    _data->writerCount++;
    _data->blob = Blob();
    _data->flushedSize = 0;
    base_type::open(&_data->blob, displayPath);
}

MemoryFileSystemOutputStream::~MemoryFileSystemOutputStream() {
    // Must close here because members are destroyed before the base class destructor runs, and the base class
    // destructor moves the written data into `_data->blob`. Without this call `_data` would be dead by then.
    destroy();
}

void MemoryFileSystemOutputStream::_flush(Buffer *) {
    // MemoryFileSystem doesn't let anyone read an entry that's open for writing, so all a flush can change is the
    // size that stat reports. BlobOutputStream::_flush copies everything written so far, so flushing after every
    // small write would be quadratic. BlobOutputStream::_close gives the entry its content without going through
    // _flush.
    _data->flushedSize = position();
}

void MemoryFileSystemOutputStream::_close(Buffer *buffer, bool canThrow) {
    // Must call base_type::_close() before releasing `_data`, because it moves the written data into `_data->blob`.
    base_type::_close(buffer, canThrow);
    _data->writerCount--;
    _data.reset();
}

} // namespace detail
