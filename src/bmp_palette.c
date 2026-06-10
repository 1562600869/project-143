#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#pragma pack(push, 1)

typedef struct {
    uint8_t  signature[2];
    uint32_t file_size;
    uint16_t reserved1;
    uint16_t reserved2;
    uint32_t data_offset;
} BMPFileHeader;

typedef struct {
    uint32_t header_size;
    int32_t  width;
    int32_t  height;
    uint16_t planes;
    uint16_t bits_per_pixel;
    uint32_t compression;
    uint32_t image_size;
    int32_t  x_pixels_per_meter;
    int32_t  y_pixels_per_meter;
    uint32_t colors_used;
    uint32_t colors_important;
} BMPInfoHeader;

typedef struct {
    uint8_t blue;
    uint8_t green;
    uint8_t red;
    uint8_t reserved;
} BMPPaletteEntry;

#pragma pack(pop)

static void print_usage(const char *prog) {
    fprintf(stderr, "BMP Palette Extractor - RGB888 for GBA/NDS\n");
    fprintf(stderr, "Usage: %s <input.bmp> [output.h]\n", prog);
    fprintf(stderr, "  input.bmp   8-bit indexed color BMP file\n");
    fprintf(stderr, "  output.h    output C header (default: palette.h)\n");
}

static char *get_guard_name(const char *filename) {
    const char *base = filename;
    for (const char *p = filename; *p; p++) {
        if (*p == '/' || *p == '\\')
            base = p + 1;
    }

    size_t len = strlen(base);
    char *guard = malloc(len + 1);
    if (!guard) return NULL;

    for (size_t i = 0; i < len; i++) {
        char c = base[i];
        if (c >= 'a' && c <= 'z')
            guard[i] = c - 'a' + 'A';
        else if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
            guard[i] = c;
        else
            guard[i] = '_';
    }
    guard[len] = '\0';
    return guard;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        print_usage(argv[0]);
        return 1;
    }

    const char *input_path = argv[1];
    const char *output_path = argc >= 3 ? argv[2] : "palette.h";

    FILE *bmp = fopen(input_path, "rb");
    if (!bmp) {
        fprintf(stderr, "Error: cannot open '%s'\n", input_path);
        return 1;
    }

    BMPFileHeader file_header;
    if (fread(&file_header, sizeof(file_header), 1, bmp) != 1) {
        fprintf(stderr, "Error: failed to read BMP file header\n");
        fclose(bmp);
        return 1;
    }

    if (file_header.signature[0] != 'B' || file_header.signature[1] != 'M') {
        fprintf(stderr, "Error: not a valid BMP file (bad signature)\n");
        fclose(bmp);
        return 1;
    }

    BMPInfoHeader info_header;
    if (fread(&info_header, sizeof(info_header), 1, bmp) != 1) {
        fprintf(stderr, "Error: failed to read BMP info header\n");
        fclose(bmp);
        return 1;
    }

    if (info_header.bits_per_pixel != 8) {
        fprintf(stderr, "Error: BMP is %d-bit, expected 8-bit indexed color\n",
                info_header.bits_per_pixel);
        fclose(bmp);
        return 1;
    }

    uint32_t color_count = info_header.colors_used;
    if (color_count == 0) {
        color_count = 256;
    }

    if (color_count > 256) {
        fprintf(stderr, "Error: invalid color count %u\n", color_count);
        fclose(bmp);
        return 1;
    }

    /* Seek to palette position: right after file header + info header */
    long palette_offset = sizeof(BMPFileHeader) + info_header.header_size;
    if (fseek(bmp, palette_offset, SEEK_SET) != 0) {
        fprintf(stderr, "Error: failed to seek to palette\n");
        fclose(bmp);
        return 1;
    }

    BMPPaletteEntry *palette = malloc(color_count * sizeof(BMPPaletteEntry));
    if (!palette) {
        fprintf(stderr, "Error: out of memory\n");
        fclose(bmp);
        return 1;
    }

    if (fread(palette, sizeof(BMPPaletteEntry), color_count, bmp) != color_count) {
        fprintf(stderr, "Error: failed to read palette data\n");
        free(palette);
        fclose(bmp);
        return 1;
    }

    fclose(bmp);

    /* Generate output header file */
    FILE *out = fopen(output_path, "w");
    if (!out) {
        fprintf(stderr, "Error: cannot create '%s'\n", output_path);
        free(palette);
        return 1;
    }

    char *guard = get_guard_name(output_path);
    if (!guard) {
        fprintf(stderr, "Error: out of memory\n");
        fclose(out);
        free(palette);
        return 1;
    }

    fprintf(out, "#ifndef %s\n", guard);
    fprintf(out, "#define %s\n\n", guard);
    fprintf(out, "#include <stdint.h>\n\n");
    fprintf(out, "/*\n");
    fprintf(out, " * Auto-generated palette from: %s\n", input_path);
    fprintf(out, " * Color count: %u\n", color_count);
    fprintf(out, " * Format: RGB888 (0x00RRGGBB)\n");
    fprintf(out, " * Usage: embed in GBA/NDS projects\n");
    fprintf(out, " */\n\n");
    fprintf(out, "#define PALETTE_SIZE %u\n\n", color_count);
    fprintf(out, "static const uint32_t palette[PALETTE_SIZE] = {\n");

    for (uint32_t i = 0; i < color_count; i++) {
        uint32_t rgb = ((uint32_t)palette[i].red   << 16) |
                       ((uint32_t)palette[i].green  <<  8) |
                       ((uint32_t)palette[i].blue);

        if (i % 8 == 0)
            fprintf(out, "    ");

        fprintf(out, "0x%06X", rgb);

        if (i < color_count - 1)
            fprintf(out, ", ");

        if (i % 8 == 7 || i == color_count - 1)
            fprintf(out, "\n");
    }

    fprintf(out, "};\n\n");
    fprintf(out, "#endif /* %s */\n", guard);

    fclose(out);
    free(guard);
    free(palette);

    printf("Extracted %u colors from '%s' -> '%s'\n", color_count, input_path, output_path);
    return 0;
}
