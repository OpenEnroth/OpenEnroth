#include "Oef.h"

#include <string_view>

#include "OefSnapshots.h"

#include "Library/Binary/BinarySerialization.h"
#include "Library/Snapshots/SnapshotSerialization.h"

#include "Utility/Exception.h"
#include "Utility/Memory/Blob.h"
#include "Utility/Streams/MemoryInputStream.h"

bool oef::detect(const Blob &blob) {
    if (blob.size() < sizeof(OefHeader))
        return false;

    MemoryInputStream stream(blob.data(), blob.size());
    OefHeader header;
    deserialize(stream, &header);

    return std::string_view(header.signature.data(), header.signature.size()) == OEF_SIGNATURE &&
           header.version == OEF_VERSION;
}

Font oef::decode(const Blob &blob) {
    if (!detect(blob))
        throw Exception("Cannot decode font '{}': not an OpenEnroth font file", blob.displayPath());

    Font result;
    deserialize(blob, &result, tags::via<OefSnapshot>);
    return result;
}

Blob oef::encode(const Font &font) {
    Blob result;
    serialize(font, &result, tags::via<OefSnapshot>);
    return result;
}
