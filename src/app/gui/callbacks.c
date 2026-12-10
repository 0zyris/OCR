#include "callbacks.h"
#include "clean_storage.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <gtk/gtk.h>

#include "image_processing.h"
#include "image_view.h"
#include "letter_cutting.h"

typedef struct
{
    GtkSpinButton *angle_spin;
    SDL_Surface *source;
    SDL_Surface *corrected;
    SDL_Surface *pre_ocr;
} RotationControls;

static void free_rotation_controls(gpointer user_data)
{
    RotationControls *rotation = user_data;
    image_free(rotation->source);
    image_free(rotation->corrected);
    image_free(rotation->pre_ocr);
    g_free(rotation);
}

void setup_rotation_controls(AppData *data, GtkSpinButton *angle_spin)
{
    RotationControls *rotation = g_new0(RotationControls, 1);
    rotation->angle_spin = angle_spin;
    g_object_set_data_full(G_OBJECT(data->window), "rotation-controls",
                           rotation, free_rotation_controls);
}

static RotationControls *get_rotation_controls(AppData *data)
{
    return g_object_get_data(G_OBJECT(data->window), "rotation-controls");
}

static void show_status(AppData *data, const char *message)
{
    gtk_label_set_text(GTK_LABEL(data->status_label), message);
}

static void load_image_preview(AppData *data, const char *filename)
{
    SDL_Surface *surface = image_load(filename);
    if (surface == NULL)
    {
        show_status(data, "Unable to load this image.");
        return;
    }

    grayscale_image(surface);
    if (!image_view_set_surface(data, surface))
    {
        image_free(surface);
        show_status(data, "Unable to display this image.");
        return;
    }

    RotationControls *rotation = get_rotation_controls(data);
    image_free(data->surface);
    image_free(rotation->source);
    image_free(rotation->corrected);
    image_free(rotation->pre_ocr);
    data->surface = surface;
    rotation->source = surface;
    surface->refcount++;
    rotation->corrected = NULL;
    rotation->pre_ocr = NULL;
    gtk_spin_button_set_value(rotation->angle_spin, 0);
    data->ocr_done = FALSE;
    gtk_widget_set_sensitive(data->save_button, FALSE);

    char *status = g_strdup_printf("Image loaded · %d × %d px",
                                   surface->w, surface->h);
    show_status(data, status);
    g_free(status);
}

void on_load_image(GtkWidget *button, gpointer user_data)
{
    (void)button;
    AppData *data = user_data;
    GtkWidget *dialog = gtk_file_chooser_dialog_new(
        "Open an image", GTK_WINDOW(data->window),
        GTK_FILE_CHOOSER_ACTION_OPEN,
        "_Cancel", GTK_RESPONSE_CANCEL,
        "_Open", GTK_RESPONSE_ACCEPT, NULL);

    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "Images (PNG, JPEG, BMP)");
    gtk_file_filter_add_pattern(filter, "*.png");
    gtk_file_filter_add_pattern(filter, "*.jpg");
    gtk_file_filter_add_pattern(filter, "*.jpeg");
    gtk_file_filter_add_pattern(filter, "*.bmp");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), filter);

    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT)
    {
        char *filename = gtk_file_chooser_get_filename(
            GTK_FILE_CHOOSER(dialog));
        load_image_preview(data, filename);
        g_free(filename);
    }
    gtk_widget_destroy(dialog);
}

static gboolean apply_rotated_surface(AppData *data, SDL_Surface *rotated)
{
    if (rotated == NULL)
    {
        show_status(data, "Rotation failed.");
        g_warning("Rotation failed: %s", SDL_GetError());
        return FALSE;
    }
    if (!image_view_set_surface(data, rotated))
    {
        image_free(rotated);
        show_status(data, "Unable to display the rotated image.");
        return FALSE;
    }
    RotationControls *rotation = get_rotation_controls(data);
    image_free(data->surface);
    image_free(rotation->pre_ocr);
    rotation->pre_ocr = NULL;
    data->surface = rotated;
    data->ocr_done = FALSE;
    gtk_widget_set_sensitive(data->save_button, FALSE);
    char *status = g_strdup_printf("Preview · %d × %d px",
                                   rotated->w, rotated->h);
    show_status(data, status);
    g_free(status);
    return TRUE;
}

void on_rotate_auto(GtkWidget *button, gpointer user_data)
{
    (void)button;
    AppData *data = user_data;
    RotationControls *rotation = get_rotation_controls(data);
    if (rotation->source == NULL)
        return;

    double angle = detect_skew_angle(rotation->source);
    SDL_Surface *corrected = rotation->source;
    if (angle != 0.0)
        corrected = rotate_image(rotation->source, angle);
    else
        corrected->refcount++;
    if (!apply_rotated_surface(data, corrected))
        return;

    image_free(rotation->corrected);
    rotation->corrected = corrected;
    corrected->refcount++;
    gtk_spin_button_set_value(rotation->angle_spin, 0);
    char *status = g_strdup_printf("Automatic rotation: %.2f degrees", angle);
    show_status(data, status);
    g_free(status);
}

void on_rotate_left(GtkWidget *button, gpointer user_data)
{
    (void)button;
    AppData *data = user_data;
    if (data->surface == NULL)
        return;
    RotationControls *rotation = get_rotation_controls(data);
    SDL_Surface *surface = data->ocr_done ? rotation->pre_ocr : data->surface;
    apply_rotated_surface(data, rotate_image_90(surface, 0));
}

void on_rotate_right(GtkWidget *button, gpointer user_data)
{
    (void)button;
    AppData *data = user_data;
    if (data->surface == NULL)
        return;
    RotationControls *rotation = get_rotation_controls(data);
    SDL_Surface *surface = data->ocr_done ? rotation->pre_ocr : data->surface;
    apply_rotated_surface(data, rotate_image_90(surface, 1));
}

void on_rotate_custom(GtkWidget *button, gpointer user_data)
{
    (void)button;
    AppData *data = user_data;
    RotationControls *rotation = get_rotation_controls(data);
    SDL_Surface *base = rotation->corrected
        ? rotation->corrected : rotation->source;
    if (base == NULL)
        return;

    gtk_spin_button_update(rotation->angle_spin);
    int angle = gtk_spin_button_get_value_as_int(rotation->angle_spin);
    apply_rotated_surface(data, rotate_image(base, angle));
}

void on_reset_rotation(GtkWidget *button, gpointer user_data)
{
    AppData *data = user_data;
    RotationControls *rotation = get_rotation_controls(data);
    gtk_spin_button_set_value(rotation->angle_spin, 0);
    on_rotate_custom(button, data);
}

void on_angle_insert_text(GtkEditable *editable, const gchar *text,
                          gint length, gint *position, gpointer user_data)
{
    (void)user_data;
    const gchar *current = gtk_entry_get_text(GTK_ENTRY(editable));
    gint start = 0;
    gint end = 0;
    if (!gtk_editable_get_selection_bounds(editable, &start, &end))
        start = end = *position;

    GString *result = g_string_new_len(current, start);
    g_string_append_len(result, text, length);
    g_string_append(result, current + end);

    int digits = 0;
    gboolean valid = TRUE;
    for (gsize i = 0; i < result->len; i++)
    {
        char ch = result->str[i];
        if (ch >= '0' && ch <= '9')
        {
            if (++digits > 3)
                valid = FALSE;
        }
        else if (ch != '-' || i != 0)
        {
            valid = FALSE;
        }
        if (!valid)
            break;
    }
    if (!valid)
        g_signal_stop_emission_by_name(editable, "insert-text");
    g_string_free(result, TRUE);
}

void on_start_ocr(GtkWidget *button, gpointer user_data)
{
    (void)button;
    AppData *data = user_data;
    clean_image_storage();
    if (!(data->surface))
    {
        show_status(data, "No image to process.");
        return;
    }

    // Save the rotated/preprocessed image to a temporary file
    const char *temp_file = "image/image_storage/temp_processing.png";
    if (IMG_SavePNG(data->surface, temp_file) != 0)
    {
        show_status(data, "Error creating temporary file.");
        return;
    }

    show_status(data, "Running OCR: binarization and segmentation...");

    // Run the pipeline on the processed image
    run_image_pipeline(temp_file);

    // Display the solved image in the UI
    SDL_Surface *solved = image_load("image/image_storage/output_solved.png");
    if (solved != NULL)
    {
        SDL_Surface *shown = SDL_ConvertSurfaceFormat(
            solved, SDL_PIXELFORMAT_RGB888, 0);
        image_free(solved);
        if (shown != NULL && image_view_set_surface(data, shown))
        {
            RotationControls *rotation = get_rotation_controls(data);
            if (data->ocr_done)
                image_free(data->surface);
            else
                rotation->pre_ocr = data->surface;
            data->surface = shown;
            show_status(data, "OCR and solving completed!");
            data->ocr_done = TRUE;
            gtk_widget_set_sensitive(data->save_button, TRUE);
        }
        else
        {
            image_free(shown);
            show_status(data, "OCR done, failed to display result.");
        }
    }
    else
    {
        show_status(data, "OCR done (no solved image generated).");
    }
}

void on_save_image(GtkWidget *button, gpointer user_data)
{
    AppData *data = user_data;

    if (!(data->surface) || !(data->ocr_done))
    {
        show_status(data, "Run OCR before saving the image.");
        return;
    }

    GtkWidget *top = gtk_widget_get_toplevel(button);
    GtkWindow *parent = GTK_IS_WINDOW(top) ? GTK_WINDOW(top) : NULL;
    GtkWidget *dialog = gtk_file_chooser_dialog_new(
        "Save Image", parent, GTK_FILE_CHOOSER_ACTION_SAVE,
        "_Cancel", GTK_RESPONSE_CANCEL,
        "_Save", GTK_RESPONSE_ACCEPT, NULL);

    GtkFileChooser *chooser = GTK_FILE_CHOOSER(dialog);
    gtk_file_chooser_set_do_overwrite_confirmation(chooser, TRUE);
    gtk_file_chooser_set_current_name(chooser, "solved_grid.png");

    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "PNG images (*.png)");
    gtk_file_filter_add_pattern(filter, "*.png");
    gtk_file_chooser_add_filter(chooser, filter);

    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT)
    {
        char *filename = gtk_file_chooser_get_filename(chooser);
        if (IMG_SavePNG(data->surface, filename) == 0)
            show_status(data, "Image saved successfully.");
        else
            show_status(data, "Error saving image.");
        g_free(filename);
    }

    gtk_widget_destroy(dialog);
}