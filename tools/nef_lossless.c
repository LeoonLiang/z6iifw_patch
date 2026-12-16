#include <stdint.h>
#include <stddef.h>
#include <string.h>

static unsigned char huffman_prefix[256];

static void init_huffman(void)
{
    static const unsigned char counts[8] = {0, 1, 4, 2, 2, 3, 1, 2};
    static const unsigned char differences[15] = {
        7, 6, 8, 5, 9, 4, 10, 3, 11, 12, 2, 0, 1, 13, 14
    };
    unsigned index = 0;
    unsigned char *lookup = huffman_prefix;
    for (unsigned length = 1; length <= 8; ++length) {
        for (unsigned i = 0; i < counts[length - 1]; ++i) {
            unsigned char entry = (unsigned char)((length << 4) | differences[index++]);
            unsigned span = 1u << (8 - length);
            while (span--) *lookup++ = entry;
        }
    }
}

static int decode_delta(unsigned payload, unsigned length)
{
    unsigned limit = 1u << length;
    int delta = (int)(payload & (limit - 1u));
    if (length && (unsigned)delta < (limit >> 1))
        delta -= (int)(limit - 1u);
    return delta;
}

int z62_decode_nef_lossless(const unsigned char *data, size_t size,
                            uint16_t *out, unsigned width, unsigned height,
                            const uint16_t seeds[4])
{
    if (!out || !data || !width || !height || width < 2 || height < 2) return 1;
    init_huffman();
    uint64_t buffer = 0;
    unsigned available = 0;
    size_t position = 0;
    int previous[2][2];
    for (unsigned y = 0; y < 2; ++y)
        for (unsigned x = 0; x < 2; ++x)
            previous[y][x] = seeds[2 * y + x];

    for (unsigned y = 0; y < height; ++y) {
        int *state = previous[y & 1u];
        int predict = state[0], other = state[1];
        uint16_t *row = out + (size_t)y * width;
        for (unsigned x = 0; x < width; ++x) {
            while (available <= 56 && position < size) {
                buffer |= (uint64_t)data[position++] << (56 - available);
                available += 8;
            }
            if (available < 8) return 2;
            unsigned char symbol = huffman_prefix[buffer >> 56];
            unsigned code_length = symbol >> 4;
            unsigned category = symbol & 15u;
            unsigned used = code_length + category;
            if (!code_length || used > available) return 3;
            unsigned value = (unsigned)(buffer >> (64 - used));
            int difference = decode_delta(value, category);
            buffer <<= used;
            available -= used;
            int sample = predict + difference;
            if ((unsigned)sample >= 16384u) return 4;
            row[x] = (uint16_t)sample;
            predict = other;
            other = sample;
        }
        state[0] = row[0];
        state[1] = row[1];
    }
    return 0;
}
