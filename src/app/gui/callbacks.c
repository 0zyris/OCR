#include <stdio.h>
#include <gtk/gtk.h>
#include <SDL2/SDL_image.h>

#include "callbacks.h"
#include "image_view.h"
#include "image_processing.h"
#include "letter_cutting.h"

static void show_status(AppData *data, const char *message)
{
    gtk_label_set_text(GTK_LABEL(data->status_label), message);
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
        SDL_Surface *original = image_load(filename);
        if (original == NULL)
        {
            show_status(data, "Unable to load this image.");
        }
        else
        {
            // The original kept for rotations is already grayscale.
            grayscale_image(original);
            SDL_Surface *shown = SDL_ConvertSurfaceFormat(
                original, SDL_PIXELFORMAT_RGB888, 0);
            if (shown != NULL && image_view_set_surface(data, shown))
            {
                image_free(data->surface);
                image_free(data->original_surface);
                data->original_surface = original;
                data->surface = shown;
                data->ocr_done = FALSE;
                gtk_widget_set_sensitive(data->save_button, FALSE);
                gtk_spin_button_set_value(
                    GTK_SPIN_BUTTON(data->angle_spin), 0);
                char *status = g_strdup_printf("Image loaded · %d × %d px",
                                               shown->w, shown->h);
                show_status(data, status);
                g_free(status);
            }
            else
            {
                image_free(shown);
                image_free(original);
                show_status(data, "Unable to display this image.");
            }
        }
        g_free(filename);
    }
    gtk_widget_destroy(dialog);
}

static void apply_rotated_surface(AppData *data, SDL_Surface *rotated)
{
    if (rotated == NULL)
    {
        show_status(data, "Rotation failed.");
        fprintf(stderr, "Rotation failed: %s\n", SDL_GetError());
        return;
    }
    if (!image_view_set_surface(data, rotated))
    {
        image_free(rotated);
        show_status(data, "Unable to display the rotated image.");
        return;
    }
    image_free(data->surface);
    data->surface = rotated;
    data->ocr_done = FALSE;
    gtk_widget_set_sensitive(data->save_button, FALSE);
    char *status = g_strdup_printf("Preview · %d × %d px",
                                   rotated->w, rotated->h);
    show_status(data, status);
    g_free(status);
}

void on_rotate_left(GtkWidget *button, gpointer user_data)
{
    (void)button;
    AppData *data = user_data;
    if (data->surface == NULL)
        return;
    apply_rotated_surface(data, rotate_image_90(data->surface, 0));
}

void on_rotate_right(GtkWidget *button, gpointer user_data)
{
    (void)button;
    AppData *data = user_data;
    if (data->surface == NULL)
        return;
    apply_rotated_surface(data, rotate_image_90(data->surface, 1));
}

void on_rotate_custom(GtkWidget *button, gpointer user_data)
{
    (void)button;
    AppData *data = user_data;
    if (data->original_surface == NULL)
        return;

    gtk_spin_button_update(GTK_SPIN_BUTTON(data->angle_spin));
    int angle = gtk_spin_button_get_value_as_int(
        GTK_SPIN_BUTTON(data->angle_spin));
    // Always rotate from the original; 0 degrees resets the image.
    apply_rotated_surface(data, rotate_image(data->original_surface, angle));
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

    // Input is restricted to ASCII, so character indices equal byte indices.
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

void on_start_ocr(GtkWidget *button, gpointer user_data) {
    (void)button;
    AppData *data = user_data;

    if (!(data->surface)){
        show_status(data, "No image to process.");
        return;
    }

    // Save the rotated/preprocessed image to a temporary file
    const char *temp_file = "image/image_storage/temp_processing.png";
    if (IMG_SavePNG(data->surface, temp_file) != 0){
        show_status(data, "Error creating temporary file.");
        return;
    }

    show_status(data, "Running OCR: binarization and segmentation...");

    // Run the pipeline on the processed image
    run_image_pipeline(temp_file);

    // Display the solved image in the UI
    SDL_Surface *solved = image_load("image/image_storage/output_solved.png");
    if (solved != NULL){
        SDL_Surface *shown = SDL_ConvertSurfaceFormat(
            solved, SDL_PIXELFORMAT_RGB888, 0);
        image_free(solved);
        if (shown != NULL && image_view_set_surface(data, shown)){
            image_free(data->surface);
            data->surface = shown;
            show_status(data, "OCR and solving completed!");
            data->ocr_done = TRUE;
            gtk_widget_set_sensitive(data->save_button, TRUE);
        } else {
            image_free(shown);
            show_status(data, "OCR done, failed to display result.");
        }
    } else {
        show_status(data, "OCR done (no solved image generated).");
    }
}

void on_save_image(GtkWidget *button, gpointer user_data) {
    AppData *data = user_data;

    if (!(data->surface) || !(data->ocr_done)){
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

    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT){
        char *filename = gtk_file_chooser_get_filename(chooser);
        if (IMG_SavePNG(data->surface, filename) == 0)
            show_status(data, "Image saved successfully.");
        else
            show_status(data, "Error saving image.");
        g_free(filename);
    }

    gtk_widget_destroy(dialog);
}