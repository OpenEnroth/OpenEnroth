#include "VidSnapshots.h"

#include "Library/Snapshots/CommonSnapshots.h"

void reconstruct(const VidEntry_MM6 &src, VidEntry *dst) {
    reconstruct(src.name, &dst->name, tags::encoding(ENCODING_ASCII));
    dst->offset = src.offset;
}
