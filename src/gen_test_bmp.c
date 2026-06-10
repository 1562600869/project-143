/*
 * gen_test_bmp.c - Generate a small test BMP with a known 4-color palette.
 *
 * Creates an 8-bit indexed BMP (4x4 pixels) with these colors:
 *   Index 0: Black   (0x000000)
 *   Index 1: Red     (0xFF0000)
 *   Index 2: Green   (0x00FF00)
 *   Index 3: Blue    (0x0000FF)
 *
 * The remaining 252 palette entries are zeroed out.
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#pragma pack(push, 1)

typedef struct {
    uint16_t bfType;
    uint32_t bfSize;
    uint16_t bfReserved1;
    uint16_t bfReserved2;
    uint32_t bfOffBits;
} BMPFileHeader;

typedef struct {
    uint32_t biSize;
    int32_t  biWidth;
    int32_t  biHeight;
    uint16_t biPlanes;
    uint16_t biBitCount;
    uint32_t biCompression;
    uint32_t biSizeImage;
    int32_t  biXPelsPerMeter;
    int32_t  biYPelsPerMeter;
    uint32_t biClrUsed;
    uint32_t biClrImportant;
} BMPInfoHeader;

typedef struct {
    uint8_t blue;
    uint8_t green;
    uint8_t red;
    uint8_t reserved;
} PaletteEntry;

#pragma pack(pop)

int main(int argc, char *argv[])
{
    const char *filename = (argc >= 2) ? argv[1] : "test.bmp";

    const int32_t width  = 4;
    const int32_t height = 4;
    const uint32_t num_colors = 256;

    /* Each row must be padded to a 4-byte boundary */
    uint32_t row_size = ((uint32_t)width + 3) & ~3u;
    uint32_t pixel_data_size = row_size * (uint32_t)height;
    uint32_t palette_size = num_colors * 4;
    uint32_t file_size = sizeof(BMPFileHeader) + sizeof(BMPInfoHeader)
                       + palette_size + pixel_data_size;
    uint32_t off_bits = sizeof(BMPFileHeader) + sizeof(BMPInfoHeader)
                      + palette_size;

    BMPFileHeader fh;
    memset(&fh, 0, sizeof(fh));
    fh.bfType    = 0x4D42; /* "BM" */
    fh.bfSize    = file_size;
    fh.bfOffBits = off_bits;

    BMPInfoHeader ih;
    memset(&ih, 0, sizeof(ih));
    ih.biSize       = sizeof(BMPInfoHeader);
    ih.biWidth      = width;
    ih.biHeight     = height;
    ih.biPlanes     = 1;
    ih.biBitCount   = 8;
    ih.biSizeImage  = pixel_data_size;
    ih.biClrUsed    = num_colors;

    /* Build palette: first 4 entries are our test colors, rest is black */
    PaletteEntry palette[256];
    memset(palette, 0, sizeof(palette));

    /* BMP stores colors as BGR */
    palette[0].red = 0x00; palette[0].green = 0x00; palette[0].blue = 0x00; /* Black */
    palette[1].red = 0xFF; palette[1].green = 0x00; palette[1].blue = 0x00; /* Red   */
    palette[2].red = 0x00; palette[2].green = 0xFF; palette[2].blue = 0x00; /* Green */
    palette[3].red = 0x00; palette[3].green = 0x00; palette[3].blue = 0xFF; /* Blue  */

    /* Build pixel data: 4x4 grid cycling through indices 0-3 */
    uint8_t *pixels = (uint8_t *)calloc(1, pixel_data_size);
    if (!pixels) {
        fprintf(stderr, "Error: allocation failed.\n");
        return 1;
    }

    for (int32_t y = 0; y < height; y++) {
        for (int32_t x = 0; x < width; x++) {
            pixels[y * row_size + x] = (uint8_t)((x + y) % 4);
        }
    }

    FILE *fp = fopen(filename, "wb");
    if (!fp) {
        fprintf(stderr, "Error: cannot create '%s'.\n", filename);
        free(pixels);
        return 1;
    }

    fwrite(&fh, sizeof(fh), 1, fp);
    fwrite(&ih, sizeof(ih), 1, fp);
    fwrite(palette, sizeof(PaletteEntry), num_colors, fp);
    fwrite(pixels, 1, pixel_data_size, fp);
    fclose(fp);

    free(pixels);
    printf("Created test BMP: %s (%dx%d, %u colors)\n",
           filename, width, height, num_colors);
    printf("  Palette entries 0-3: Black, Red, Green, Blue\n");
    return 0;
}
