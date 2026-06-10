/*
 * bmp_palette.c - BMP Palette Extractor for GBA/NDS
 *
 * Reads an 8-bit indexed color BMP file, extracts the palette colors
 * in RGB888 format, and outputs a C header file containing a color
 * array ready to be embedded in GBA/NDS game projects.
 *
 * Usage: bmp_palette <input.bmp> [output.h]
 *
 * If output.h is omitted, the default output filename is derived
 * from the input filename (e.g. sprite.bmp -> sprite_palette.h).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

/* ---------- BMP structure definitions ---------- */

#pragma pack(push, 1)

typedef struct {
    uint16_t bfType;        /* "BM" signature                */
    uint32_t bfSize;        /* File size in bytes            */
    uint16_t bfReserved1;   /* Reserved, must be 0           */
    uint16_t bfReserved2;   /* Reserved, must be 0           */
    uint32_t bfOffBits;     /* Offset from file start to pixel data */
} BMPFileHeader;            /* 14 bytes                      */

typedef struct {
    uint32_t biSize;        /* DIB header size (40)          */
    int32_t  biWidth;       /* Image width in pixels         */
    int32_t  biHeight;      /* Image height in pixels        */
    uint16_t biPlanes;      /* Number of planes (1)          */
    uint16_t biBitCount;    /* Bits per pixel (8 for indexed)*/
    uint32_t biCompression; /* Compression method (0=none)   */
    uint32_t biSizeImage;   /* Image data size               */
    int32_t  biXPelsPerMeter;
    int32_t  biYPelsPerMeter;
    uint32_t biClrUsed;     /* Number of colors in palette   */
    uint32_t biClrImportant;/* Number of important colors    */
} BMPInfoHeader;            /* 40 bytes                      */

typedef struct {
    uint8_t blue;
    uint8_t green;
    uint8_t red;
    uint8_t reserved;       /* Usually 0                     */
} BMPPaletteEntry;          /* 4 bytes per entry             */

#pragma pack(pop)

/* ---------- Utility functions ---------- */

/* Convert a BMP BGR palette entry to RGB888 (0xRRGGBB) */
static uint32_t bgr_to_rgb888(const BMPPaletteEntry *entry)
{
    return ((uint32_t)entry->red   << 16) |
           ((uint32_t)entry->green <<  8) |
           ((uint32_t)entry->blue);
}

/* Convert RGB888 to GBA/NDS BGR555 (15-bit, 0xBBBGGGGGRRRRR) */
static uint16_t rgb888_to_bgr555(uint32_t rgb888)
{
    uint8_t r = (rgb888 >> 16) & 0xFF;
    uint8_t g = (rgb888 >>  8) & 0xFF;
    uint8_t b = (rgb888      ) & 0xFF;

    /* Scale 8-bit channels down to 5-bit */
    r >>= 3;
    g >>= 3;
    b >>= 3;

    return (uint16_t)((b << 10) | (g << 5) | r);
}

/* Build an output header filename from the input BMP path */
static char *make_header_name(const char *bmp_path)
{
    /* Find the last '/' or '\\' for directory separator */
    const char *base = bmp_path;
    const char *p = bmp_path;
    while (*p) {
        if (*p == '/' || *p == '\\')
            base = p + 1;
        p++;
    }

    /* Copy the basename and strip the extension */
    size_t len = strlen(base);
    char *out = (char *)malloc(len + 16); /* extra room for "_palette.h" */
    if (!out) return NULL;

    /* Find last '.' in basename */
    const char *dot = strrchr(base, '.');
    size_t stem_len = dot ? (size_t)(dot - base) : len;

    memcpy(out, base, stem_len);
    strcpy(out + stem_len, "_palette.h");
    return out;
}

/* Convert a path like "foo/bar.bmp" to a valid C identifier prefix "bar" */
static char *make_identifier(const char *bmp_path)
{
    const char *base = bmp_path;
    const char *p = bmp_path;
    while (*p) {
        if (*p == '/' || *p == '\\')
            base = p + 1;
        p++;
    }

    size_t len = strlen(base);
    char *id = (char *)malloc(len + 1);
    if (!id) return NULL;

    const char *dot = strrchr(base, '.');
    size_t stem_len = dot ? (size_t)(dot - base) : len;

    for (size_t i = 0; i < stem_len; i++) {
        char c = base[i];
        /* Replace non-alphanumeric characters with underscores */
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '_')) {
            id[i] = '_';
        } else {
            id[i] = c;
        }
    }
    id[stem_len] = '\0';
    return id;
}

/* ---------- Main extraction logic ---------- */

int main(int argc, char *argv[])
{
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <input.bmp> [output.h]\n", argv[0]);
        fprintf(stderr, "\nReads an 8-bit indexed BMP and outputs a C header\n");
        fprintf(stderr, "with the palette as RGB888 and BGR555 (GBA/NDS) arrays.\n");
        return 1;
    }

    const char *bmp_path = argv[1];
    char *hdr_path = NULL;

    if (argc >= 3) {
        hdr_path = argv[2];
    } else {
        hdr_path = make_header_name(bmp_path);
        if (!hdr_path) {
            fprintf(stderr, "Error: memory allocation failed.\n");
            return 1;
        }
    }

    /* Open the BMP file */
    FILE *fp = fopen(bmp_path, "rb");
    if (!fp) {
        fprintf(stderr, "Error: cannot open '%s'.\n", bmp_path);
        if (argc < 3) free(hdr_path);
        return 1;
    }

    /* Read and validate the file header */
    BMPFileHeader file_hdr;
    if (fread(&file_hdr, sizeof(file_hdr), 1, fp) != 1) {
        fprintf(stderr, "Error: failed to read BMP file header.\n");
        fclose(fp);
        if (argc < 3) free(hdr_path);
        return 1;
    }

    if (file_hdr.bfType != 0x4D42) { /* "BM" in little-endian */
        fprintf(stderr, "Error: '%s' is not a valid BMP file (bad signature).\n",
                bmp_path);
        fclose(fp);
        if (argc < 3) free(hdr_path);
        return 1;
    }

    /* Read and validate the DIB info header */
    BMPInfoHeader info_hdr;
    if (fread(&info_hdr, sizeof(info_hdr), 1, fp) != 1) {
        fprintf(stderr, "Error: failed to read BMP info header.\n");
        fclose(fp);
        if (argc < 3) free(hdr_path);
        return 1;
    }

    if (info_hdr.biBitCount != 8) {
        fprintf(stderr, "Error: BMP must be 8-bit indexed (found %d-bit).\n",
                info_hdr.biBitCount);
        fclose(fp);
        if (argc < 3) free(hdr_path);
        return 1;
    }

    if (info_hdr.biCompression != 0) {
        fprintf(stderr, "Error: compressed BMP files are not supported.\n");
        fclose(fp);
        if (argc < 3) free(hdr_path);
        return 1;
    }

    /* Determine palette size */
    uint32_t num_colors = info_hdr.biClrUsed;
    if (num_colors == 0) {
        /* When biClrUsed is 0 for 8-bit BMP, the palette has 256 entries */
        num_colors = 256;
    }
    if (num_colors > 256) {
        fprintf(stderr, "Warning: palette has %u colors, clamping to 256.\n",
                num_colors);
        num_colors = 256;
    }

    printf("BMP: %s\n", bmp_path);
    printf("  Dimensions: %d x %d\n", info_hdr.biWidth, info_hdr.biHeight);
    printf("  Bit depth:  %d\n", info_hdr.biBitCount);
    printf("  Colors:     %u\n", num_colors);

    /* Read the palette */
    BMPPaletteEntry *palette = (BMPPaletteEntry *)malloc(
        num_colors * sizeof(BMPPaletteEntry));
    if (!palette) {
        fprintf(stderr, "Error: memory allocation failed.\n");
        fclose(fp);
        if (argc < 3) free(hdr_path);
        return 1;
    }

    /* The palette starts right after the DIB header (offset 54 from file start) */
    if (fread(palette, sizeof(BMPPaletteEntry), num_colors, fp) != num_colors) {
        fprintf(stderr, "Error: failed to read palette entries.\n");
        free(palette);
        fclose(fp);
        if (argc < 3) free(hdr_path);
        return 1;
    }

    fclose(fp);

    /* Build the C identifier from the input filename */
    char *ident = make_identifier(bmp_path);
    if (!ident) {
        fprintf(stderr, "Error: memory allocation failed.\n");
        free(palette);
        if (argc < 3) free(hdr_path);
        return 1;
    }

    /* Write the output header file */
    FILE *out = fopen(hdr_path, "w");
    if (!out) {
        fprintf(stderr, "Error: cannot create '%s'.\n", hdr_path);
        free(ident);
        free(palette);
        if (argc < 3) free(hdr_path);
        return 1;
    }

    /* Build uppercase identifier for macro names */
    char *ident_upper = strdup(ident);
    if (!ident_upper) {
        fprintf(stderr, "Error: memory allocation failed.\n");
        free(ident);
        free(palette);
        if (argc < 3) free(hdr_path);
        return 1;
    }
    for (char *u = ident_upper; *u; u++) {
        if (*u >= 'a' && *u <= 'z') *u -= 32;
    }

    /* Uppercase guard macro */
    char guard[256];
    snprintf(guard, sizeof(guard), "%s_PALETTE_H", ident_upper);

    fprintf(out, "/*\n");
    fprintf(out, " * %s\n", hdr_path);
    fprintf(out, " * Auto-generated palette from: %s\n", bmp_path);
    fprintf(out, " * Image size: %d x %d, Colors: %u\n",
            info_hdr.biWidth, info_hdr.biHeight, num_colors);
    fprintf(out, " */\n\n");

    fprintf(out, "#ifndef %s\n", guard);
    fprintf(out, "#define %s\n\n", guard);

    fprintf(out, "#include <stdint.h>\n\n");

    /* Palette count macro */
    fprintf(out, "#define %s_PALETTE_SIZE %u\n\n", ident_upper, num_colors);

    /* RGB888 palette array */
    fprintf(out, "/* Palette in RGB888 format (0xRRGGBB) */\n");
    fprintf(out, "static const uint32_t %s_palette_rgb888[%u] = {\n",
            ident, num_colors);
    for (uint32_t i = 0; i < num_colors; i++) {
        uint32_t rgb = bgr_to_rgb888(&palette[i]);
        if (i % 8 == 0) fprintf(out, "    ");
        fprintf(out, "0x%06X", rgb);
        if (i < num_colors - 1) fprintf(out, ",");
        if (i % 8 == 7 || i == num_colors - 1)
            fprintf(out, "\n");
        else
            fprintf(out, " ");
    }
    fprintf(out, "};\n\n");

    /* BGR555 palette array (GBA/NDS native format) */
    fprintf(out, "/* Palette in BGR555 format for GBA/NDS (15-bit) */\n");
    fprintf(out, "static const uint16_t %s_palette_bgr555[%u] = {\n",
            ident, num_colors);
    for (uint32_t i = 0; i < num_colors; i++) {
        uint32_t rgb = bgr_to_rgb888(&palette[i]);
        uint16_t bgr555 = rgb888_to_bgr555(rgb);
        if (i % 8 == 0) fprintf(out, "    ");
        fprintf(out, "0x%04X", bgr555);
        if (i < num_colors - 1) fprintf(out, ",");
        if (i % 8 == 7 || i == num_colors - 1)
            fprintf(out, "\n");
        else
            fprintf(out, " ");
    }
    fprintf(out, "};\n\n");

    fprintf(out, "#endif /* %s */\n", guard);

    fclose(out);

    printf("Output: %s\n", hdr_path);
    printf("  Arrays: %s_palette_rgb888[] (uint32_t, RGB888)\n", ident);
    printf("          %s_palette_bgr555[] (uint16_t, BGR555 for GBA/NDS)\n", ident);

    free(ident_upper);
    free(ident);
    free(palette);
    if (argc < 3) free(hdr_path);

    return 0;
}
