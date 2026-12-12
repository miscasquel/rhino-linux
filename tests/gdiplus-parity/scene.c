/* scene.c — GDI+ rendering probe for the Grasshopper canvas primitives.
 *
 * Draws one primitive (or all of them) into a 480x320 32-bpp ARGB bitmap and
 * dumps raw BGRA bytes. Run the same binary against Wine's builtin gdiplus and
 * against Microsoft's gdiplus and diff the dumps.
 *
 * Build (mingw-w64):
 *   x86_64-w64-mingw32-gcc -O2 -o scene.exe scene.c -lgdiplus -lgdi32 -luser32
 * Run:
 *   wine scene.exe out.raw [all|capsule|wire|grad|list|text|lines]
 */
#define COBJMACROS 1
#include <windows.h>
#include <gdiplus/gdiplus.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(call) do { GpStatus s_ = (call); if (s_ != Ok) { \
    fprintf(stderr, "%s:%d: %s -> %d\n", __FILE__, __LINE__, #call, s_); failures++; } } while (0)

static void draw_capsule(GpGraphics *g, REAL left, REAL top, REAL right, REAL bottom, REAL radius, BOOL gradient)
{
    GpPath *path;
    GpPen *edge;

    CHECK(GdipCreatePath(FillModeWinding, &path));
    /* same arc order as GH_CapsuleRenderEngine.CreateRoundedRectangle */
    CHECK(GdipAddPathArc(path, left, top, 2*radius, 2*radius, 180.0f, 90.0f));
    CHECK(GdipAddPathArc(path, left, bottom - 2*radius, 2*radius, 2*radius, 90.0f, 90.0f));
    CHECK(GdipAddPathArc(path, right - 2*radius, bottom - 2*radius, 2*radius, 2*radius, 0.0f, 90.0f));
    CHECK(GdipAddPathArc(path, right - 2*radius, top, 2*radius, 2*radius, 270.0f, 90.0f));
    CHECK(GdipClosePathFigure(path));

    if (gradient)
    {
        GpRectF box = { left, top, right - left, bottom - top };
        GpLineGradient *grad;
        CHECK(GdipCreateLineBrushFromRect(&box, 0xC8FFFFFF, 0x00FFFFFF,
                                          LinearGradientModeVertical, WrapModeTile, &grad));
        CHECK(GdipCreatePen2((GpBrush *)grad, 1.0f, UnitWorld, &edge));
        CHECK(GdipDeleteBrush((GpBrush *)grad));
    }
    else
    {
        CHECK(GdipCreatePen1(0xFF343434, 1.0f, UnitWorld, &edge));
    }
    CHECK(GdipSetPenLineJoin(edge, LineJoinRound));
    CHECK(GdipDrawPath(g, edge, path));
    CHECK(GdipDeletePen(edge));
    CHECK(GdipDeletePath(path));
}

static void draw_grip(GpGraphics *g, REAL x, REAL y)
{
    GpSolidFill *b1, *b2;
    CHECK(GdipCreateSolidFill(0xFFC8C8C8, &b1));
    CHECK(GdipCreateSolidFill(0xFF646464, &b2));
    CHECK(GdipFillEllipse(g, (GpBrush *)b2, x - 4.0f, y - 4.0f, 8.0f, 8.0f));
    CHECK(GdipFillEllipse(g, (GpBrush *)b1, x - 2.0f, y - 2.0f, 4.0f, 4.0f));
    CHECK(GdipDeleteBrush((GpBrush *)b1));
    CHECK(GdipDeleteBrush((GpBrush *)b2));
}

static void draw_wire(GpGraphics *g, REAL x0, REAL y0, REAL x1, REAL y1, REAL width,
                      BOOL gradient, BOOL compound)
{
    REAL dx = x1 - x0, dy = y1 - y0;
    REAL k = 0.75f * (dy < 0 ? -dy : dy);
    REAL c = (dx < 0 ? -dx : dx) * 0.5f;
    GpPath *path;
    GpPen *pen;

    if (c < k) c = k;
    CHECK(GdipCreatePath(FillModeWinding, &path));
    CHECK(GdipAddPathBezier(path, x0, y0, x0 + c, y0, x1 - c, y1, x1, y1));
    if (gradient)
    {
        GpRectF box = { x0 < x1 ? x0 : x1, y0 < y1 ? y0 : y1, dx < 0 ? -dx : dx, dy < 0 ? -dy : dy };
        GpLineGradient *brush;
        CHECK(GdipCreateLineBrushFromRect(&box, 0xFF4A4A4A, 0xFF969696,
                                          LinearGradientModeVertical, WrapModeTile, &brush));
        CHECK(GdipCreatePen2((GpBrush *)brush, width, UnitWorld, &pen));
        CHECK(GdipDeleteBrush((GpBrush *)brush));
    }
    else
    {
        CHECK(GdipCreatePen1(0xFF4A4A4A, width, UnitWorld, &pen));
    }
    if (compound)
    {
        REAL compound_array[4] = { 0.0f, 0.4f, 0.6f, 1.0f };
        CHECK(GdipSetPenCompoundArray(pen, compound_array, 4));
    }
    CHECK(GdipDrawPath(g, pen, path));
    CHECK(GdipDeletePen(pen));
    CHECK(GdipDeletePath(path));
}

static void draw_text(GpGraphics *g, const WCHAR *text, REAL x, REAL y, TextRenderingHint hint)
{
    GpFontFamily *family = NULL;
    GpFont *font = NULL;
    GpStringFormat *fmt = NULL;
    GpSolidFill *brush = NULL;
    GpRectF box = { x, y, 400.0f, 40.0f };

    if (GdipCreateFontFamilyFromName(L"Segoe UI", NULL, &family) != Ok ||
        GdipCreateFont(family, 9.0f, FontStyleRegular, UnitPoint, &font) != Ok)
    {
        if (family) GdipDeleteFontFamily(family);
        if (GdipCreateFontFamilyFromName(L"Tahoma", NULL, &family) != Ok ||
            GdipCreateFont(family, 9.0f, FontStyleRegular, UnitPoint, &font) != Ok)
        {
            fprintf(stderr, "no usable font family\n");
            failures++;
            if (family) GdipDeleteFontFamily(family);
            return;
        }
    }
    CHECK(GdipCreateStringFormat(0, 0, &fmt));
    CHECK(GdipSetStringFormatAlign(fmt, StringAlignmentCenter));
    CHECK(GdipSetStringFormatLineAlign(fmt, StringAlignmentCenter));
    CHECK(GdipCreateSolidFill(0xFF282828, &brush));
    CHECK(GdipSetTextRenderingHint(g, hint));
    CHECK(GdipDrawString(g, text, -1, font, &box, fmt, (GpBrush *)brush));
    CHECK(GdipDeleteBrush((GpBrush *)brush));
    CHECK(GdipDeleteStringFormat(fmt));
    CHECK(GdipDeleteFont(font));
    CHECK(GdipDeleteFontFamily(family));
}

static void draw_lines(GpGraphics *g)
{
    GpPen *p;
    int i;

    /* 1px horizontal lines at integer and fractional y */
    for (i = 0; i < 8; i++)
    {
        REAL y = 20.0f + i * 12.0f + (i % 4) * 0.25f;
        CHECK(GdipCreatePen1(0xFF000000, 1.0f, UnitPixel, &p));
        CHECK(GdipDrawLine(g, p, 20.0f, y, 200.0f, y));
        CHECK(GdipDeletePen(p));
    }
    /* 3px horizontal lines at integer and fractional y */
    for (i = 0; i < 8; i++)
    {
        REAL y = 140.0f + i * 12.0f + (i % 4) * 0.25f;
        CHECK(GdipCreatePen1(0xFF000000, 3.0f, UnitPixel, &p));
        CHECK(GdipDrawLine(g, p, 20.0f, y, 200.0f, y));
        CHECK(GdipDeletePen(p));
    }
    /* 1px vertical lines at integer and fractional x */
    for (i = 0; i < 8; i++)
    {
        REAL x = 240.0f + i * 12.0f + (i % 4) * 0.25f;
        CHECK(GdipCreatePen1(0xFF000000, 1.0f, UnitPixel, &p));
        CHECK(GdipDrawLine(g, p, x, 20.0f, x, 200.0f));
        CHECK(GdipDeletePen(p));
    }
    /* 1px circle and 3px circle */
    CHECK(GdipCreatePen1(0xFF000000, 1.0f, UnitPixel, &p));
    CHECK(GdipDrawEllipse(g, p, 260.0f, 220.0f, 60.0f, 60.0f));
    CHECK(GdipDeletePen(p));
    CHECK(GdipCreatePen1(0xFF000000, 3.0f, UnitPixel, &p));
    CHECK(GdipDrawEllipse(g, p, 340.0f, 220.0f, 60.0f, 60.0f));
    CHECK(GdipDeletePen(p));
}

static void draw_gh_capsule(GpGraphics *g, REAL left, REAL top, REAL right, REAL bottom, REAL radius)
{
    GpPath *path;
    GpPen *pen;
    REAL d = 2.0f * radius;

    CHECK(GdipCreatePath(FillModeAlternate, &path));
    /* GH_CapsuleRenderEngine.CreateRoundedRectangle adds only the four arcs and
     * calls CloseAllFigures (plural); the left edge is the closing segment. */
    CHECK(GdipAddPathArc(path, left, top, d, d, 180.0f, 90.0f));
    CHECK(GdipAddPathArc(path, right - d, top, d, d, 270.0f, 90.0f));
    CHECK(GdipAddPathArc(path, right - d, bottom - d, d, d, 0.0f, 90.0f));
    CHECK(GdipAddPathArc(path, left, bottom - d, d, d, 90.0f, 90.0f));
    CHECK(GdipClosePathFigures(path));
    CHECK(GdipCreatePen1(0xFF343434, 1.0f, UnitWorld, &pen));
    CHECK(GdipSetPenLineJoin(pen, LineJoinRound));
    CHECK(GdipDrawPath(g, pen, path));
    CHECK(GdipDeletePen(pen));
    CHECK(GdipDeletePath(path));
}

int main(int argc, char **argv)
{
    GpBitmap *bitmap = NULL;
    GpGraphics *graphics = NULL;
    BitmapData data;
    GpRect lock_rect;
    FILE *f;
    ULONG_PTR token;
    GdiplusStartupInput input;
    const char *out, *scene = "all";
    BOOL use_hdc = FALSE;
    HDC hdc = NULL;
    HBITMAP hbitmap = NULL;
    BYTE *dib_bits = NULL;

    if (argc < 2 || argc > 4)
    {
        fprintf(stderr, "usage: %s out.raw [all|capsule|wire|grad|list|text|lines] [bitmap|hdc]\n", argv[0]);
        return 2;
    }
    out = argv[1];
    if (argc >= 3) scene = argv[2];
    if (argc == 4 && !strcmp(argv[3], "hdc")) use_hdc = TRUE;

    input.GdiplusVersion = 1;
    input.DebugEventCallback = NULL;
    input.SuppressBackgroundThread = FALSE;
    input.SuppressExternalCodecs = FALSE;
    if (GdiplusStartup(&token, &input, NULL) != Ok)
    {
        fprintf(stderr, "GdiplusStartup failed\n");
        return 1;
    }
    CHECK(GdipCreateBitmapFromScan0(480, 320, 0, PixelFormat32bppARGB, NULL, &bitmap));
    if (use_hdc)
    {
        BITMAPINFO bih = { 0 };
        bih.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bih.bmiHeader.biWidth = 480;
        bih.bmiHeader.biHeight = -320;
        bih.bmiHeader.biPlanes = 1;
        bih.bmiHeader.biBitCount = 32;
        bih.bmiHeader.biCompression = BI_RGB;
        hbitmap = CreateDIBSection(0, &bih, DIB_RGB_COLORS, (void **)&dib_bits, NULL, 0);
        hdc = CreateCompatibleDC(0);
        SelectObject(hdc, hbitmap);
        CHECK(GdipCreateFromHDC(hdc, &graphics));
        for (int i = 0; i < 480 * 320; i++)
            ((DWORD *)dib_bits)[i] = 0; /* transparent black */
        CHECK(GdipSetSmoothingMode(graphics, SmoothingModeAntiAlias));
        CHECK(GdipSetPixelOffsetMode(graphics, PixelOffsetModeDefault));
        CHECK(GdipSetCompositingMode(graphics, CompositingModeSourceOver));
        {
            GpSolidFill *bg;
            CHECK(GdipCreateSolidFill(0xFFF4F4F4, &bg));
            CHECK(GdipFillRectangle(graphics, (GpBrush *)bg, 0.0f, 0.0f, 480.0f, 320.0f));
            CHECK(GdipDeleteBrush((GpBrush *)bg));
        }
    }
    else
    {
        CHECK(GdipGetImageGraphicsContext((GpImage *)bitmap, &graphics));
        CHECK(GdipSetSmoothingMode(graphics, SmoothingModeAntiAlias));
        CHECK(GdipSetPixelOffsetMode(graphics, PixelOffsetModeDefault));
        CHECK(GdipSetCompositingMode(graphics, CompositingModeSourceOver));
        CHECK(GdipGraphicsClear(graphics, 0xFFF4F4F4));
    }

    if (!strcmp(scene, "all"))
    {
        draw_capsule(graphics, 20.0f, 20.0f, 200.0f, 80.0f, 6.0f, FALSE);
        draw_capsule(graphics, 220.5f, 20.5f, 460.5f, 80.5f, 6.0f, TRUE);
        draw_grip(graphics, 20.0f, 40.0f);
        draw_grip(graphics, 220.5f, 40.5f);
        draw_wire(graphics, 20.0f, 110.0f, 460.0f, 190.0f, 3.0f, FALSE, FALSE);
        draw_wire(graphics, 20.5f, 210.5f, 460.5f, 290.5f, 3.0f, FALSE, FALSE);
        draw_wire(graphics, 20.0f, 150.0f, 460.0f, 240.0f, 5.0f, TRUE, FALSE);
        draw_wire(graphics, 20.0f, 250.0f, 460.0f, 120.0f, 5.0f, FALSE, TRUE);
        draw_text(graphics, L"Grasshopper canvas 9pt", 40.0f, 260.0f, TextRenderingHintClearTypeGridFit);
        draw_text(graphics, L"Grasshopper canvas 9pt", 40.0f, 285.0f, TextRenderingHintAntiAlias);
    }
    else if (!strcmp(scene, "capsule"))
    {
        draw_capsule(graphics, 20.0f, 20.0f, 200.0f, 80.0f, 6.0f, FALSE);
        draw_capsule(graphics, 220.5f, 20.5f, 460.5f, 80.5f, 6.0f, FALSE);
        draw_capsule(graphics, 20.0f, 120.0f, 200.0f, 180.0f, 6.0f, TRUE);
        draw_capsule(graphics, 220.5f, 120.5f, 460.5f, 180.5f, 6.0f, TRUE);
    }
    else if (!strcmp(scene, "wire"))
    {
        draw_wire(graphics, 20.0f, 40.0f, 460.0f, 120.0f, 3.0f, FALSE, FALSE);
        draw_wire(graphics, 20.5f, 140.5f, 460.5f, 220.5f, 3.0f, FALSE, FALSE);
        draw_wire(graphics, 20.0f, 240.0f, 460.0f, 300.0f, 3.0f, FALSE, FALSE);
        draw_wire(graphics, 20.0f, 300.0f, 460.0f, 250.0f, 3.0f, FALSE, FALSE);
    }
    else if (!strcmp(scene, "grad"))
    {
        draw_wire(graphics, 20.0f, 40.0f, 460.0f, 160.0f, 5.0f, TRUE, FALSE);
        draw_wire(graphics, 20.0f, 200.0f, 460.0f, 300.0f, 4.0f, TRUE, FALSE);
    }
    else if (!strcmp(scene, "list"))
    {
        draw_wire(graphics, 20.0f, 40.0f, 460.0f, 160.0f, 5.0f, FALSE, TRUE);
        draw_wire(graphics, 20.0f, 200.0f, 460.0f, 300.0f, 5.0f, TRUE, TRUE);
    }
    else if (!strcmp(scene, "tree"))
    {
        GpPath *path;
        GpPen *pen;
        REAL compound[4] = { 0.0f, 0.35f, 0.65f, 1.0f };
        REAL dashes[2] = { 3.0f, 0.5f };
        CHECK(GdipCreatePath(FillModeWinding, &path));
        CHECK(GdipAddPathBezier(path, 20.0f, 40.0f, 240.0f, 40.0f, 240.0f, 160.0f, 460.0f, 160.0f));
        CHECK(GdipCreatePen1(0xFF4A4A4A, 5.0f, UnitWorld, &pen));
        CHECK(GdipSetPenCompoundArray(pen, compound, 4));
        CHECK(GdipSetPenDashArray(pen, dashes, 2));
        CHECK(GdipSetPenDashCap197819(pen, DashCapRound));
        CHECK(GdipDrawPath(graphics, pen, path));
        CHECK(GdipDeletePen(pen));
        CHECK(GdipDeletePath(path));

        CHECK(GdipCreatePath(FillModeWinding, &path));
        CHECK(GdipAddPathBezier(path, 20.0f, 220.0f, 240.0f, 220.0f, 240.0f, 300.0f, 460.0f, 300.0f));
        CHECK(GdipCreatePen1(0xFF4A4A4A, 5.0f, UnitWorld, &pen));
        CHECK(GdipSetPenDashArray(pen, dashes, 2));
        CHECK(GdipSetPenDashCap197819(pen, DashCapRound));
        CHECK(GdipDrawPath(graphics, pen, path));
        CHECK(GdipDeletePen(pen));
        CHECK(GdipDeletePath(path));
    }
    else if (!strcmp(scene, "dashline"))
    {
        GpPath *path;
        GpPen *pen;
        REAL dashes[2] = { 3.0f, 0.5f };

        CHECK(GdipCreatePath(FillModeWinding, &path));
        CHECK(GdipAddPathLine(path, 20.0f, 50.0f, 460.0f, 50.0f));
        CHECK(GdipCreatePen1(0xFF000000, 5.0f, UnitPixel, &pen));
        CHECK(GdipSetPenDashArray(pen, dashes, 2));
        CHECK(GdipSetPenDashCap197819(pen, DashCapRound));
        CHECK(GdipDrawPath(graphics, pen, path));
        CHECK(GdipDeletePen(pen));
        CHECK(GdipDeletePath(path));

        CHECK(GdipCreatePath(FillModeWinding, &path));
        CHECK(GdipAddPathLine(path, 20.0f, 150.0f, 460.0f, 150.0f));
        CHECK(GdipCreatePen1(0xFF000000, 5.0f, UnitPixel, &pen));
        CHECK(GdipSetPenDashArray(pen, dashes, 2));
        CHECK(GdipSetPenDashCap197819(pen, DashCapFlat));
        CHECK(GdipDrawPath(graphics, pen, path));
        CHECK(GdipDeletePen(pen));
        CHECK(GdipDeletePath(path));
    }
    else if (!strcmp(scene, "joins"))
    {
        GpPath *path;
        GpPen *pen;
        GpLineJoin joins[3] = { LineJoinRound, LineJoinMiter, LineJoinBevel };
        int j;

        for (j = 0; j < 3; j++)
        {
            CHECK(GdipCreatePath(FillModeWinding, &path));
            CHECK(GdipAddPathLine(path, 40.0f, 80.0f + j * 80.0f, 140.0f, 40.0f + j * 80.0f));
            CHECK(GdipAddPathLine(path, 240.0f, 80.0f + j * 80.0f, 340.0f, 40.0f + j * 80.0f));
            CHECK(GdipCreatePen1(0xFF303030, 10.0f, UnitPixel, &pen));
            CHECK(GdipSetPenLineJoin(pen, joins[j]));
            CHECK(GdipDrawPath(graphics, pen, path));
            CHECK(GdipDeletePen(pen));
            CHECK(GdipDeletePath(path));
        }
    }
    else if (!strcmp(scene, "zoom"))
    {
        /* Grasshopper's canvas applies a zoom transform to world-unit pens. */
        GpPath *path;
        GpPen *pen;

        CHECK(GdipScaleWorldTransform(graphics, 2.35f, 2.35f, MatrixOrderAppend));

        CHECK(GdipCreatePath(FillModeWinding, &path));
        CHECK(GdipAddPathArc(path, 20.0f, 20.0f, 12.0f, 12.0f, 180.0f, 90.0f));
        CHECK(GdipAddPathArc(path, 20.0f, 68.0f, 12.0f, 12.0f, 90.0f, 90.0f));
        CHECK(GdipAddPathArc(path, 188.0f, 68.0f, 12.0f, 12.0f, 0.0f, 90.0f));
        CHECK(GdipAddPathArc(path, 188.0f, 20.0f, 12.0f, 12.0f, 270.0f, 90.0f));
        CHECK(GdipClosePathFigure(path));
        CHECK(GdipCreatePen1(0xFF343434, 1.0f, UnitWorld, &pen));
        CHECK(GdipSetPenLineJoin(pen, LineJoinRound));
        CHECK(GdipDrawPath(graphics, pen, path));
        CHECK(GdipDeletePen(pen));
        CHECK(GdipDeletePath(path));

        CHECK(GdipCreatePath(FillModeWinding, &path));
        CHECK(GdipAddPathBezier(path, 20.0f, 110.0f, 120.0f, 110.0f, 100.0f, 150.0f, 200.0f, 150.0f));
        CHECK(GdipCreatePen1(0xFF4A4A4A, 3.0f, UnitWorld, &pen));
        CHECK(GdipDrawPath(graphics, pen, path));
        CHECK(GdipDeletePen(pen));
        CHECK(GdipDeletePath(path));

        CHECK(GdipResetWorldTransform(graphics));
    }
    else if (!strcmp(scene, "ghcapsule"))
    {
        /* GH component/panel capsule at the canvas zoom: the left edge is the
         * closing segment of the path, so CloseAllFigures must close it. */
        CHECK(GdipScaleWorldTransform(graphics, 1.384083f, 1.384083f, MatrixOrderAppend));
        draw_gh_capsule(graphics, 20.0f, 20.0f, 180.0f, 120.0f, 3.0f);
        CHECK(GdipResetWorldTransform(graphics));
    }
    else if (!strcmp(scene, "text"))
    {
        draw_text(graphics, L"Grasshopper canvas 9pt", 40.0f, 60.0f, TextRenderingHintClearTypeGridFit);
        draw_text(graphics, L"Grasshopper canvas 9pt", 40.0f, 100.0f, TextRenderingHintAntiAlias);
        draw_text(graphics, L"Grasshopper canvas 9pt", 40.0f, 140.0f, TextRenderingHintAntiAliasGridFit);
        draw_text(graphics, L"Grasshopper canvas 9pt", 40.0f, 180.0f, TextRenderingHintSingleBitPerPixelGridFit);
    }
    else if (!strcmp(scene, "lines"))
    {
        draw_lines(graphics);
    }
    else
    {
        fprintf(stderr, "unknown scene '%s'\n", scene);
        return 2;
    }

    if (use_hdc)
    {
        f = fopen(out, "wb");
        if (!f)
        {
            perror(out);
            return 1;
        }
        fwrite(dib_bits, 1, 480 * 320 * 4, f);
        fclose(f);
        GdipDeleteGraphics(graphics);
        DeleteObject(hbitmap);
        DeleteDC(hdc);
    }
    else
    {
        lock_rect.X = 0; lock_rect.Y = 0; lock_rect.Width = 480; lock_rect.Height = 320;
        CHECK(GdipBitmapLockBits(bitmap, &lock_rect, ImageLockModeRead, PixelFormat32bppARGB, &data));
        f = fopen(out, "wb");
        if (!f)
        {
            perror(out);
            GdipBitmapUnlockBits(bitmap, &data);
            GdipDeleteGraphics(graphics);
            GdipDisposeImage((GpImage *)bitmap);
            GdiplusShutdown(token);
            return 1;
        }
        for (int y = 0; y < 320; y++)
            fwrite((BYTE *)data.Scan0 + (ptrdiff_t)y * data.Stride, 1, 480 * 4, f);
        fclose(f);
        CHECK(GdipBitmapUnlockBits(bitmap, &data));
        GdipDeleteGraphics(graphics);
        GdipDisposeImage((GpImage *)bitmap);
    }

    GdiplusShutdown(token);
    return failures ? 1 : 0;
}
