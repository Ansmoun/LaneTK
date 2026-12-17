#include "lane/svg.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_svg(void)
{
    if (!lane_svg_available()) {
        printf("SKIP svg (libresvg no disponible en este entorno)\n");
        return;
    }

    const char *svg =
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"32\" height=\"32\">"
        "<rect width=\"32\" height=\"32\" fill=\"#ff0000\"/></svg>";
    FILE *f = fopen("/tmp/lane_test.svg", "wb");
    assert(f);
    fwrite(svg, 1, strlen(svg), f);
    fclose(f);

    cairo_surface_t *s = lane_svg_render_file("/tmp/lane_test.svg", 64, 64);
    assert(s);
    assert(cairo_image_surface_get_width(s) == 64);
    assert(cairo_image_surface_get_height(s) == 64);
    assert(cairo_surface_status(s) == CAIRO_STATUS_SUCCESS);
    cairo_surface_destroy(s);

    assert(lane_svg_render_file("/tmp/lane_no_existe.svg", 64, 64) == NULL);
    assert(lane_svg_render_file("/tmp/lane_test.svg", 0, 64) == NULL);
    remove("/tmp/lane_test.svg");

    printf("OK svg\n");
}

int main(void)
{
    test_svg();
    printf("test_svg TODO OK\n");
    return 0;
}
