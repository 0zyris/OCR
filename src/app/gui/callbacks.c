#include "callbacks.h"
#include "clean_storage.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <gtk/gtk.h>

#include "image_processing.h"
#include "image_view.h"
#include "letter_cutting.h"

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
    double angle = detect_skew_angle(surface);
    gboolean rotation_failed = FALSE;
    if (angle != 0.0)
    {
        SDL_Surface *rotated = rotate_image(surface, angle);
        if (rotated == NULL)
        {
            rotation_failed = TRUE;
            g_warning("Automatic rotation failed: %s", SDL_GetError());
        }
        else
        {
            image_free(surface);
            surface = rotated;
        }
    }

    if (!image_view_set_surface(data, surface))
    {
        image_free(surface);
        show_status(data, "Unable to display this image.");
        return;
    }

    image_free(data->surface);
    data->surface = surface;
    data->ocr_done = FALSE;
    gtk_widget_set_sensitive(data->save_button, FALSE);

    if (rotation_failed)
    {
        show_status(data, "Image loaded. Automatic rotation failed.");
        return;
    }

    char *status = angle == 0.0
        ? g_strdup_printf("Image loaded · %d × %d px", surface->w, surface->h)
        : g_strdup_printf("Image loaded · Automatic rotation: %.2f degrees",
                          angle);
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
            image_free(data->surface);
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