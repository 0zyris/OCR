#include <gtk/gtk.h>
#include "layout.h"
#include "callbacks.h"
#include "image_view.h"

static void add_class(GtkWidget *widget, const char *class_name)
{
    GtkStyleContext *context = gtk_widget_get_style_context(widget);
    gtk_style_context_add_class(context, class_name);
}

static GtkWidget *make_label(const char *text, const char *class_name)
{
    GtkWidget *label = gtk_label_new(text);
    gtk_label_set_xalign(GTK_LABEL(label), 0.0);
    if (class_name != NULL)
        add_class(label, class_name);
    return label;
}

static GtkWidget *make_button(const char *label, const char *class_name,
                              GCallback callback, AppData *data)
{
    GtkWidget *button = gtk_button_new_with_label(label);
    if (class_name != NULL)
        add_class(button, class_name);
    g_signal_connect(button, "clicked", callback, data);
    return button;
}

void layout_load_css(void)
{
    GtkCssProvider *provider = gtk_css_provider_new();
    GError *error = NULL;
    // The stylesheet path is relative to the project root.
    if (!gtk_css_provider_load_from_path(
            provider, "src/app/gui/style.css", &error))
    {
        g_warning("Unable to load src/gui/style.css: %s", error->message);
        g_clear_error(&error);
    }
    else
    {
        gtk_style_context_add_provider_for_screen(
            gdk_screen_get_default(),
            GTK_STYLE_PROVIDER(provider),
            GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    }
    g_object_unref(provider);
}

void layout_build(GtkApplication *app, AppData *data)
{
    layout_load_css();
    data->window = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(data->window), "OCR Word Search Solver");
    gtk_window_set_default_size(GTK_WINDOW(data->window), 1120, 740);
    gtk_widget_set_size_request(data->window, 720, 480);

    GtkWidget *header = gtk_header_bar_new();
    gtk_header_bar_set_show_close_button(GTK_HEADER_BAR(header), TRUE);
    gtk_header_bar_set_title(GTK_HEADER_BAR(header), "OCR Word Search Solver");
    gtk_header_bar_set_subtitle(
        GTK_HEADER_BAR(header),
        "Image preparation workspace");
    add_class(header, "app-header");
    gtk_window_set_titlebar(GTK_WINDOW(data->window), header);

    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    add_class(root, "app-root");
    gtk_container_add(GTK_CONTAINER(data->window), root);

    // Display scaling leaves the OCR surface unchanged.
    GtkWidget *main_area = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_margin_start(main_area, 24);
    gtk_widget_set_margin_end(main_area, 16);
    gtk_widget_set_margin_top(main_area, 24);
    gtk_widget_set_margin_bottom(main_area, 24);
    gtk_box_pack_start(GTK_BOX(root), main_area, TRUE, TRUE, 0);

    GtkWidget *preview_title = make_label("Image preview", "section-title");
    gtk_box_pack_start(GTK_BOX(main_area), preview_title, FALSE, FALSE, 0);

    GtkWidget *preview_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    add_class(preview_card, "preview-card");
    gtk_box_pack_start(GTK_BOX(main_area), preview_card, TRUE, TRUE, 0);

    data->preview_stack = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(data->preview_stack),
                                  GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_box_pack_start(GTK_BOX(preview_card), data->preview_stack,
                       TRUE, TRUE, 0);

    GtkWidget *empty_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_halign(empty_box, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(empty_box, GTK_ALIGN_CENTER);
    GtkWidget *empty_title = make_label(
        "Your image will appear here",
        "empty-title");
    gtk_label_set_xalign(GTK_LABEL(empty_title), 0.5);
    GtkWidget *empty_hint = make_label(
        "Choose an image to start preparing your puzzle",
        "muted");
    gtk_label_set_xalign(GTK_LABEL(empty_hint), 0.5);
    gtk_box_pack_start(GTK_BOX(empty_box), empty_title, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(empty_box), empty_hint, FALSE, FALSE, 0);
    gtk_stack_add_named(GTK_STACK(data->preview_stack), empty_box, "empty");

    data->drawing_area = gtk_drawing_area_new();
    gtk_widget_set_hexpand(data->drawing_area, TRUE);
    gtk_widget_set_vexpand(data->drawing_area, TRUE);
    g_signal_connect(data->drawing_area, "draw",
                     G_CALLBACK(image_view_draw), data);
    gtk_stack_add_named(GTK_STACK(data->preview_stack),
                        data->drawing_area, "preview");

    data->status_label = make_label("No image loaded", "muted");
    gtk_box_pack_start(
        GTK_BOX(main_area), data->status_label, FALSE, FALSE, 0);

    // Tool sidebar.
    GtkWidget *side = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_set_size_request(side, 276, -1);
    gtk_widget_set_margin_start(side, 6);
    gtk_widget_set_margin_end(side, 24);
    gtk_widget_set_margin_top(side, 24);
    gtk_widget_set_margin_bottom(side, 24);
    gtk_box_pack_start(GTK_BOX(root), side, FALSE, FALSE, 0);

    GtkWidget *tools_title = make_label("Tools", "section-title");
    gtk_box_pack_start(GTK_BOX(side), tools_title, FALSE, FALSE, 0);

    GtkWidget *load_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    add_class(load_card, "tool-card");
    gtk_box_pack_start(GTK_BOX(side), load_card, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(load_card),
                       make_label("SOURCE IMAGE", "eyebrow"), FALSE, FALSE, 0);
    GtkWidget *load_button = make_button(
        "+  Load image",
        "primary-button",
        G_CALLBACK(on_load_image),
        data);
    gtk_box_pack_start(GTK_BOX(load_card), load_button, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(load_card),
                       make_label(
                           "PNG, JPG or BMP · Grayscale is automatic",
                           "small-hint"),
                       FALSE, FALSE, 0);

    GtkWidget *rotate_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    add_class(rotate_card, "tool-card");
    gtk_box_pack_start(GTK_BOX(side), rotate_card, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(rotate_card),
                       make_label("ROTATION", "eyebrow"), FALSE, FALSE, 0);

    GtkWidget *quick_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(rotate_card), quick_row, FALSE, FALSE, 0);
    GtkWidget *left = make_button("Rotate Left", "secondary-button",
                                  G_CALLBACK(on_rotate_left), data);
    GtkWidget *right = make_button("Rotate Right", "secondary-button",
                                   G_CALLBACK(on_rotate_right), data);
    gtk_box_pack_start(GTK_BOX(quick_row), left, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(quick_row), right, TRUE, TRUE, 0);

    GtkWidget *auto_rotate = make_button("Auto Rotate", "secondary-button",
                                         G_CALLBACK(on_rotate_auto), data);
    gtk_box_pack_start(GTK_BOX(rotate_card), auto_rotate, FALSE, FALSE, 0);

    GtkWidget *angle_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(rotate_card), angle_row, FALSE, FALSE, 0);
    GtkWidget *angle_spin = gtk_spin_button_new_with_range(-999, 999, 1);
    gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(angle_spin), TRUE);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(angle_spin), 0);
    gtk_entry_set_width_chars(GTK_ENTRY(angle_spin), 5);
    g_signal_connect(angle_spin, "insert-text",
                     G_CALLBACK(on_angle_insert_text), NULL);
    setup_rotation_controls(data, GTK_SPIN_BUTTON(angle_spin));
    gtk_box_pack_start(GTK_BOX(angle_row), angle_spin, TRUE, TRUE, 0);

    GtkWidget *reset = make_button("0°", "secondary-button",
                                   G_CALLBACK(on_reset_rotation), data);
    gtk_box_pack_start(GTK_BOX(angle_row), reset, FALSE, FALSE, 0);
    GtkWidget *custom = make_button("Custom Angle", "secondary-button",
                                    G_CALLBACK(on_rotate_custom), data);
    gtk_box_pack_start(GTK_BOX(rotate_card), custom, FALSE, FALSE, 0);

    // Start OCR
    GtkWidget *ocr_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    add_class(ocr_card, "tool-card");
    gtk_box_pack_start(GTK_BOX(side), ocr_card, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(ocr_card),
                       make_label("PROCESSING", "eyebrow"),
                       FALSE, FALSE, 0);

    // Connect the button to on_start_ocr defined in callbacks.c
    GtkWidget *ocr_button = make_button(
        "Run OCR",
        "primary-button",
        G_CALLBACK(on_start_ocr),
        data);
    gtk_box_pack_start(GTK_BOX(ocr_card), ocr_button, FALSE, FALSE, 0);

    // Save image button (disabled until OCR has run)
    data->save_button = make_button(
        "Save image",
        "secondary-button",
        G_CALLBACK(on_save_image),
        data);
    gtk_widget_set_sensitive(data->save_button, FALSE);
    data->ocr_done = FALSE;
    gtk_box_pack_start(GTK_BOX(ocr_card), data->save_button,
                       FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(ocr_card),
                       make_label(
                           "Binarization, segmentation and cutting",
                           "small-hint"),
                       FALSE, FALSE, 0);
}