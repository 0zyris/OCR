#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "image_processing.h"

#define PI 3.14159265358979323846
#define MAX_SIDE 1000
#define MAX_INK_SAMPLES 40000
#define MIN_INK_PIXELS 20
#define GLYPH_COLS 5
#define GLYPH_ROWS 7
#define GLYPH_SIZE (GLYPH_COLS * GLYPH_ROWS)
#define TURN_COUNT 4
#define MIN_GLYPHS 12

typedef struct
{
    int x;
    int y;
} Point;

/* Bitmap templates for choosing among the four reading orientations. */
static const unsigned char glyphs[][GLYPH_ROWS] = {
    {14, 17, 17, 31, 17, 17, 17}, /* A */
    {30, 17, 17, 30, 17, 17, 30}, /* B */
    {14, 17, 16, 16, 16, 17, 14}, /* C */
    {30, 17, 17, 17, 17, 17, 30}, /* D */
    {31, 16, 16, 30, 16, 16, 31}, /* E */
    {31, 16, 16, 30, 16, 16, 16}, /* F */
    {14, 17, 16, 23, 17, 17, 15}, /* G */
    {17, 17, 17, 31, 17, 17, 17}, /* H */
    { 4,  4,  4,  4,  4,  4,  4}, /* I */
    { 7,  2,  2,  2,  2, 18, 12}, /* J */
    {17, 18, 20, 24, 20, 18, 17}, /* K */
    {16, 16, 16, 16, 16, 16, 31}, /* L */
    {17, 27, 21, 21, 17, 17, 17}, /* M */
    {17, 25, 21, 21, 19, 17, 17}, /* N */
    {14, 17, 17, 17, 17, 17, 14}, /* O */
    {30, 17, 17, 30, 16, 16, 16}, /* P */
    {14, 17, 17, 17, 21, 18, 13}, /* Q */
    {30, 17, 17, 30, 20, 18, 17}, /* R */
    {15, 16, 16, 14,  1,  1, 30}, /* S */
    {31,  4,  4,  4,  4,  4,  4}, /* T */
    {17, 17, 17, 17, 17, 17, 14}, /* U */
    {17, 17, 17, 17, 17, 10,  4}, /* V */
    {17, 17, 17, 21, 21, 27, 17}, /* W */
    {17, 17, 10,  4, 10, 17, 17}, /* X */
    {17, 17, 10,  4,  4,  4,  4}, /* Y */
    {31,  1,  2,  4,  8, 16, 31}, /* Z */
};

static int otsu_threshold(const size_t histogram[256], size_t total)
{
    double sum = 0.0;
    for (int t = 0; t < 256; t++)
        sum += (double)t * histogram[t];

    double low_sum = 0.0;
    double best_score = 0.0;
    size_t low_count = 0;
    int threshold = -1;

    for (int t = 0; t < 255; t++)
    {
        low_count += histogram[t];
        low_sum += (double)t * histogram[t];
        size_t high_count = total - low_count;
        if (low_count == 0 || high_count == 0)
            continue;

        double difference = low_sum / low_count
                           - (sum - low_sum) / high_count;
        double score = (double)low_count * high_count
                     * difference * difference;
        if (score > best_score)
        {
            best_score = score;
            threshold = t;
        }
    }
    return threshold;
}

static Uint8 *read_ink(SDL_Surface *surface, int *width, int *height)
{
    int longest = surface->w > surface->h ? surface->w : surface->h;
    int step = 1 + (longest - 1) / MAX_SIDE;
    *width = 1 + (surface->w - 1) / step;
    *height = 1 + (surface->h - 1) / step;

    size_t count = (size_t)*width * *height;
    Uint8 *mask = malloc(count);
    if (mask == NULL)
        return NULL;

    bool must_lock = SDL_MUSTLOCK(surface);
    if (must_lock && SDL_LockSurface(surface) != 0)
    {
        free(mask);
        return NULL;
    }

    size_t histogram[256] = {0};

    for (int y = 0; y < *height; y++)
    {
        int source_y = y * step;
        const Uint8 *row = (const Uint8 *)surface->pixels
                         + (size_t)source_y * surface->pitch;

        for (int x = 0; x < *width; x++)
        {
            int source_x = x * step;
            Uint32 pixel;
            Uint8 r, g, b;
            memcpy(&pixel, row + (size_t)source_x * sizeof(pixel),
                   sizeof(pixel));
            SDL_GetRGB(pixel, surface->format, &r, &g, &b);
            Uint8 gray = (Uint8)((299 * r + 587 * g + 114 * b) / 1000);
            mask[y * *width + x] = gray;
            histogram[gray]++;
        }
    }

    if (must_lock)
        SDL_UnlockSurface(surface);

    int threshold = otsu_threshold(histogram, count);
    for (size_t i = 0; i < count; i++)
        mask[i] = mask[i] <= threshold;

    return mask;
}

/* Mark isolated ink before clearing it so the scan order has no effect. */
static void remove_isolated_ink(Uint8 *mask, int width, int height)
{
    for (int y = 0; y < height; y++)
    {
        for (int x = 0; x < width; x++)
        {
            int index = y * width + x;
            if (mask[index] == 0)
                continue;

            int neighbours = 0;
            for (int ny = y > 0 ? y - 1 : y;
                 ny <= y + 1 && ny < height; ny++)
            {
                for (int nx = x > 0 ? x - 1 : x;
                     nx <= x + 1 && nx < width; nx++)
                {
                    neighbours += mask[ny * width + nx] != 0;
                }
            }
            if (neighbours == 1)
                mask[index] = 2;
        }
    }

    for (int i = 0; i < width * height; i++)
        mask[i] = mask[i] == 1;
}

static void add_projection(double *profile, double coord)
{
    int bin = (int)coord;
    double fraction = coord - bin;
    profile[bin] += 1.0 - fraction;
    profile[bin + 1] += fraction;
}

static double projection_score(const Point *points, int count, double angle,
                               double *rows, double *columns, int size)
{
    memset(rows, 0, (size_t)size * sizeof(*rows));
    memset(columns, 0, (size_t)size * sizeof(*columns));

    double radians = angle * PI / 180.0;
    double c = cos(radians);
    double s = sin(radians);
    double offset = size / 2.0;

    for (int i = 0; i < count; i++)
    {
        Point p = points[i];
        add_projection(rows, s * p.x + c * p.y + offset);
        add_projection(columns, c * p.x - s * p.y + offset);
    }

    double score = 0.0;
    for (int i = 1; i < size - 1; i++)
    {
        double row = rows[i - 1] + 2.0 * rows[i] + rows[i + 1];
        double col = columns[i - 1] + 2.0 * columns[i] + columns[i + 1];
        score += row * row + col * col;
    }
    return score;
}

static double align_axes(const Uint8 *mask, int width, int height)
{
    int dark = 0;
    for (int i = 0; i < width * height; i++)
        dark += mask[i] != 0;
    if (dark < MIN_INK_PIXELS)
        return 0.0;

    int sample_step = 1 + (dark - 1) / MAX_INK_SAMPLES;
    int sample_count = 1 + (dark - 1) / sample_step;
    int size = (int)ceil(hypot(width, height)) + 6;
    Point *points = malloc((size_t)sample_count * sizeof(*points));
    double *profiles = malloc(2 * (size_t)size * sizeof(*profiles));
    if (points == NULL || profiles == NULL)
    {
        free(points);
        free(profiles);
        return 0.0;
    }

    int seen = 0;
    int used = 0;
    for (int y = 0; y < height; y++)
    {
        for (int x = 0; x < width; x++)
        {
            if (mask[y * width + x] && seen++ % sample_step == 0)
                points[used++] = (Point){x - width / 2, y - height / 2};
        }
    }

    /* Row and column scores repeat every 90 degrees. */
    double best = 0.0;
    double zero_score = projection_score(points, used, 0.0, profiles,
                                         profiles + size, size);
    double best_score = zero_score;

    for (int step = -45; step < 45; step++)
    {
        double score = projection_score(points, used, step, profiles,
                                        profiles + size, size);
        if (score > best_score)
        {
            best_score = score;
            best = step;
        }
    }

    double coarse = best;
    for (int step = -9; step <= 9; step++)
    {
        double angle = coarse + step / 10.0;
        double score = projection_score(points, used, angle, profiles,
                                        profiles + size, size);
        if (score > best_score)
        {
            best_score = score;
            best = angle;
        }
    }

    free(points);
    free(profiles);

    /* Ignore tiny or weak improvements over the current alignment. */
    if (fabs(best) < 0.2 || best_score < zero_score * 1.005)
        return 0.0;

    if (best < -45.0)
        best += 90.0;
    if (best >= 45.0)
        best -= 90.0;
    return best;
}

/* Read one 8-connected component and enqueue each ink pixel once. */
static int take_component(Uint8 *mask, int width, int height, Point *points,
                          Point start)
{
    int length = 1;
    points[0] = start;
    mask[start.y * width + start.x] = 0;

    for (int i = 0; i < length; i++)
    {
        Point p = points[i];
        for (int y = p.y > 0 ? p.y - 1 : p.y;
             y <= p.y + 1 && y < height; y++)
        {
            for (int x = p.x > 0 ? p.x - 1 : p.x;
                 x <= p.x + 1 && x < width; x++)
            {
                if (mask[y * width + x] != 0)
                {
                    mask[y * width + x] = 0;
                    points[length++] = (Point){x, y};
                }
            }
        }
    }
    return length;
}

static void project_point(Point p, double c, double s, double *x, double *y)
{
    *x = c * p.x - s * p.y;
    *y = s * p.x + c * p.y;
}

static double glyph_score(const double cells[GLYPH_SIZE], int count,
                          double aspect)
{
    double norm = 0.0;
    for (int i = 0; i < GLYPH_SIZE; i++)
        norm += (double)cells[i] * cells[i];

    double best = 0.0;
    for (size_t model = 0; model < sizeof(glyphs) / sizeof(*glyphs); model++)
    {
        double overlap = 0.0;
        int ink = 0;

        for (int y = 0; y < GLYPH_ROWS; y++)
        {
            for (int x = 0; x < GLYPH_COLS; x++)
            {
                if (glyphs[model][y] & (1U << (GLYPH_COLS - 1 - x)))
                {
                    overlap += cells[y * GLYPH_COLS + x];
                    ink++;
                }
            }
        }

        double expected_aspect = model == 'I' - 'A' ? 0.22 : 0.78;
        double score = 0.65 * overlap / sqrt(norm * ink)
                     + 0.35 * overlap / count
                     - 0.15 * fabs(log(aspect / expected_aspect));
        if (score > best)
            best = score;
    }
    return best;
}

static void quarter_turn(double *x, double *y)
{
    double old_x = *x;
    *x = 1.0 - *y;
    *y = old_x;
}

static bool score_component(const Point *points, int count, int max_side,
                            double c, double s, double scores[TURN_COUNT])
{
    double xmin, xmax, ymin, ymax;
    project_point(points[0], c, s, &xmin, &ymin);
    xmax = xmin;
    ymax = ymin;

    for (int i = 1; i < count; i++)
    {
        double x, y;
        project_point(points[i], c, s, &x, &y);
        xmin = fmin(xmin, x);
        ymin = fmin(ymin, y);
        xmax = fmax(xmax, x);
        ymax = fmax(ymax, y);
    }

    double width = xmax - xmin + 1.0;
    double height = ymax - ymin + 1.0;
    double shape = fmin(width, height) / fmax(width, height);
    double density = count / (width * height);

    if (width > max_side || height > max_side || shape < 0.12
        || fmax(width, height) < 7.0 || density < 0.10 || density > 0.93)
        return false;

    /* Spread ink across nearby cells to reduce sampling artifacts. */
    double cells[TURN_COUNT][GLYPH_SIZE] = {{0.0}};
    for (int i = 0; i < count; i++)
    {
        double x, y;
        project_point(points[i], c, s, &x, &y);
        x = (x - xmin + 0.5) / width;
        y = (y - ymin + 0.5) / height;

        for (int k = 0; k < TURN_COUNT; k++)
        {
            double gx = fmin(GLYPH_COLS - 1.0,
                             fmax(0.0, x * GLYPH_COLS - 0.5));
            double gy = fmin(GLYPH_ROWS - 1.0,
                             fmax(0.0, y * GLYPH_ROWS - 0.5));
            int col = (int)gx;
            int row = (int)gy;
            int next_col = col + (col + 1 < GLYPH_COLS);
            int next_row = row + (row + 1 < GLYPH_ROWS);
            double fx = gx - col;
            double fy = gy - row;
            cells[k][row * GLYPH_COLS + col] += (1.0 - fx) * (1.0 - fy);
            cells[k][row * GLYPH_COLS + next_col] += fx * (1.0 - fy);
            cells[k][next_row * GLYPH_COLS + col] += (1.0 - fx) * fy;
            cells[k][next_row * GLYPH_COLS + next_col] += fx * fy;
            quarter_turn(&x, &y);
        }
    }

    for (int k = 0; k < TURN_COUNT; k++)
    {
        double aspect = k % 2 == 0 ? width / height : height / width;
        scores[k] += glyph_score(cells[k], count, aspect);
    }

    return true;
}

static int reading_orientation(Uint8 *mask, int width, int height,
                               double angle)
{
    Point *points = malloc((size_t)width * height * sizeof(*points));
    if (points == NULL)
        return 0;

    int max_side = (width < height ? width : height) / 5;
    double radians = angle * PI / 180.0;
    double c = cos(radians);
    double s = sin(radians);
    double scores[TURN_COUNT] = {0.0};
    int glyph_count = 0;

    for (int y = 0; y < height; y++)
    {
        for (int x = 0; x < width; x++)
        {
            if (mask[y * width + x] == 0)
                continue;

            int count = take_component(mask, width, height, points,
                                       (Point){x, y});
            if (count >= 12 && count <= max_side * max_side)
                glyph_count += score_component(points, count, max_side,
                                               c, s, scores);
        }
    }
    free(points);

    if (glyph_count < MIN_GLYPHS)
        return 0;

    int best = 0;
    for (int k = 1; k < TURN_COUNT; k++)
    {
        if (scores[k] > scores[best])
            best = k;
    }

    double second = 0.0;
    for (int k = 0; k < TURN_COUNT; k++)
    {
        if (k != best)
            second = fmax(second, scores[k]);
    }

    if (scores[best] < 0.54 * glyph_count
        || scores[best] - second < 0.014 * glyph_count)
        return 0;

    return 90 * best;
}

double detect_skew_angle(SDL_Surface *surface)
{
    if (surface == NULL || surface->format == NULL
        || surface->format->format != SDL_PIXELFORMAT_RGB888
        || surface->w <= 0 || surface->h <= 0)
        return 0.0;

    int width, height;
    Uint8 *mask = read_ink(surface, &width, &height);
    if (mask == NULL)
        return 0.0;

    remove_isolated_ink(mask, width, height);
    double angle = align_axes(mask, width, height);
    angle += reading_orientation(mask, width, height, angle);
    free(mask);

    if (angle > 180.0)
        angle -= 360.0;
    return angle;
}

