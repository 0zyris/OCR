#include "callbacks.h"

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

    if (data->surface == NULL)
    {
        show_status(data, "Aucune image à traiter.");
        return;
    }

    // The cutting pipeline reads the displayed image from a file.
    const char *temp_file = "image/image_storage/temp_processing.png";
    if (IMG_SavePNG(data->surface, temp_file) != 0)
    {
        show_status(data, "Erreur lors de la création du fichier temporaire.");
        return;
    }

    show_status(data, "OCR en cours : Binarisation et découpage...");
    run_image_pipeline(temp_file);

    show_status(data, "OCR terminé ! Lettres extraites dans image_storage.");
}
