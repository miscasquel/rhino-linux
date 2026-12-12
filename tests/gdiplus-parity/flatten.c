/* flatten.c — dump the geometry GDI+ produces for a cubic bezier and an arc.
 *
 * Calls GdipFlattenPath / GdipWidenPath and prints the resulting points, so the
 * native and builtin implementations' approximation can be compared exactly.
 */
#define COBJMACROS 1
#include <windows.h>
#include <gdiplus/gdiplus.h>
#include <stdio.h>

static void dump_path(const char *label, GpPath *path)
{
    INT count = 0, i;
    GpPointF *points;
    BYTE *types;

    GdipGetPointCount(path, &count);
    points = malloc(sizeof(*points) * (count ? count : 1));
    types = malloc(count ? count : 1);
    GdipGetPathPoints(path, points, count);
    GdipGetPathTypes(path, types, count);
    printf("%s count=%d\n", label, count);
    for (i = 0; i < count; i++)
        printf("  %.6f %.6f t=%u\n", points[i].X, points[i].Y, types[i]);
    free(points);
    free(types);
}

int main(void)
{
    ULONG_PTR token;
    GdiplusStartupInput input;
    GpPath *path;
    GpPen *pen;
    float flatness;

    input.GdiplusVersion = 1;
    input.DebugEventCallback = NULL;
    input.SuppressBackgroundThread = FALSE;
    input.SuppressExternalCodecs = FALSE;
    if (GdiplusStartup(&token, &input, NULL) != Ok)
        return 1;

    /* exactly GH_Painter.ConnectionPath: (20,110) -> (460,190), c=220 */
    for (flatness = 0.25f; flatness >= 0.006f; flatness /= 4.0f)
    {
        char label[64];
        GdipCreatePath(FillModeWinding, &path);
        GdipAddPathBezier(path, 20.0f, 110.0f, 240.0f, 110.0f, 240.0f, 190.0f, 460.0f, 190.0f);
        GdipFlattenPath(path, NULL, flatness);
        snprintf(label, sizeof(label), "bezier flatness=%.4f", flatness);
        dump_path(label, path);
        GdipDeletePath(path);
    }

    /* circle as GH's rounded rectangle would have it, r=30 */
    GdipCreatePath(FillModeWinding, &path);
    GdipAddPathArc(path, 260.0f, 220.0f, 60.0f, 60.0f, 0.0f, 360.0f);
    GdipClosePathFigure(path);
    GdipFlattenPath(path, NULL, 0.25f);
    dump_path("circle flatness=0.25", path);
    GdipDeletePath(path);

    /* widened wire outline, what GdipDrawPath actually fills */
    GdipCreatePath(FillModeWinding, &path);
    GdipAddPathBezier(path, 20.0f, 110.0f, 240.0f, 110.0f, 240.0f, 190.0f, 460.0f, 190.0f);
    GdipCreatePen1(0xFF000000, 3.0f, UnitPixel, &pen);
    GdipWidenPath(path, pen, NULL, 0.25f);
    dump_path("widen 3px flatness=0.25", path);
    GdipDeletePen(pen);
    GdipDeletePath(path);

    /* widened compound band, what a GH list wire becomes */
    GdipCreatePath(FillModeWinding, &path);
    GdipAddPathBezier(path, 20.0f, 110.0f, 240.0f, 110.0f, 240.0f, 190.0f, 460.0f, 190.0f);
    GdipCreatePen1(0xFF000000, 5.0f, UnitPixel, &pen);
    {
        REAL compound[4] = { 0.0f, 0.4f, 0.6f, 1.0f };
        GdipSetPenCompoundArray(pen, compound, 4);
    }
    GdipWidenPath(path, pen, NULL, 0.25f);
    dump_path("widen compound flatness=0.25", path);
    GdipDeletePen(pen);
    GdipDeletePath(path);

    /* widened V with a round join, to check the join geometry */
    GdipCreatePath(FillModeWinding, &path);
    GdipAddPathLine(path, 40.0f, 80.0f, 140.0f, 40.0f);
    GdipAddPathLine(path, 240.0f, 80.0f, 340.0f, 40.0f);
    GdipCreatePen1(0xFF000000, 10.0f, UnitPixel, &pen);
    GdipSetPenLineJoin(pen, LineJoinRound);
    GdipWidenPath(path, pen, NULL, 0.25f);
    dump_path("widen round join", path);
    GdipDeletePen(pen);
    GdipDeletePath(path);

    /* widened compound straight line, flat caps */
    GdipCreatePath(FillModeWinding, &path);
    GdipAddPathLine(path, 5.0f, 10.0f, 50.0f, 10.0f);
    GdipCreatePen1(0xFF000000, 10.0f, UnitPixel, &pen);
    {
        REAL compound[4] = { 0.0f, 0.4f, 0.6f, 1.0f };
        GdipSetPenCompoundArray(pen, compound, 4);
    }
    GdipWidenPath(path, pen, NULL, 0.25f);
    dump_path("widen compound line", path);
    GdipDeletePen(pen);
    GdipDeletePath(path);

    /* widened compound ellipse, exercises closed band outlines */
    GdipCreatePath(FillModeWinding, &path);
    GdipAddPathEllipse(path, 20.0f, 20.0f, 100.0f, 60.0f);
    GdipCreatePen1(0xFF000000, 5.0f, UnitPixel, &pen);
    {
        REAL compound[4] = { 0.0f, 0.4f, 0.6f, 1.0f };
        GdipSetPenCompoundArray(pen, compound, 4);
    }
    GdipWidenPath(path, pen, NULL, 0.25f);
    dump_path("widen compound ellipse", path);
    GdipDeletePen(pen);
    GdipDeletePath(path);

    GdiplusShutdown(token);
    return 0;
}
