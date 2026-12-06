#pragma once

#include <cstring>
#include <algorithm>
#include <string>
#include <string_view>

#include "Testing/Unit/UnitTest.h"

#include "Utility/Streams/InputStream.h"
#include "Utility/Streams/OutputStream.h"

/**
 * @param size                          Size of the data.
 * @return                              Data for `testInPlaceMixed`, the alphabet repeated over and over.
 */
inline std::string inPlaceTestData(size_t size) {
    std::string result;
    for (size_t i = 0; i < size; i++)
        result += static_cast<char>('a' + i % 26);
    return result;
}

/**
 * Reads the whole stream with `readInPlace` mixed with plain reads, and checks that it holds the given data and that
 * `readInPlace` had to refill the stream's buffer.
 *
 * @param input                         Stream to read.
 * @param data                          Data the stream should hold, more than fits into its buffer.
 */
inline void testInPlaceMixed(InputStream *input, std::string_view data) {
    std::string result;
    auto consume = [&](size_t maxSize) {
        return input->readInPlace([&](const void *buffer, size_t bufferSize) {
            size_t bytes = std::min(bufferSize, maxSize);
            result.append(static_cast<const char *>(buffer), bytes);
            return bytes;
        });
    };

    int rounds = 0;
    while (consume(data.size()) > 0) { // Takes everything buffered, so that the next call has to refill.
        consume(50);
        char c;
        result.append(&c, input->read(&c, 1));
        rounds++;
    }

    EXPECT_EQ(result, data);
    EXPECT_EQ(input->position(), data.size());
    EXPECT_GE(rounds, 2); // The data didn't fit into one buffer, so readInPlace had to refill.
}

/**
 * Writes the given data with `writeInPlace` mixed with plain writes and closes the stream, then checks what was written
 * and that `writeInPlace` had to make room in the stream's buffer.
 *
 * @param output                        Stream to write into.
 * @param data                          Data to write, more than fits into the stream's buffer.
 * @param readBack                      Called after the stream is closed, returns what ended up written. The result
 *                                      can't point into anything the close released.
 */
template<class ReadBack>
void testInPlaceMixed(OutputStream *output, std::string_view data, ReadBack readBack) {
    std::string_view rest = data;
    auto produce = [&](size_t maxSize) {
        output->writeInPlace([&](void *buffer, size_t bufferSize) {
            size_t bytes = std::min({bufferSize, maxSize, rest.size()});
            memcpy(buffer, rest.data(), bytes);
            rest.remove_prefix(bytes);
            return bytes;
        });
    };

    int rounds = 0;
    while (!rest.empty()) {
        produce(rest.size()); // Fills all the free space, so that the next call has to make room.
        produce(50);
        if (!rest.empty()) {
            output->write(rest.data(), 1);
            rest.remove_prefix(1);
        }
        rounds++;
    }
    EXPECT_EQ(output->position(), data.size());
    output->close();

    EXPECT_EQ(readBack(), data);
    EXPECT_GE(rounds, 2); // The data didn't fit into one buffer, so writeInPlace had to make room.
}
