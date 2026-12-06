CC = gcc

CFLAGS = -Wall -Wextra -Werror -Iinclude -g -O0 -fopenmp \
	`pkg-config --cflags sdl2 SDL2_image`

LDLIBS = `pkg-config --libs sdl2 SDL2_image`

APP_PKGS = gtk+-3.0 sdl2 SDL2_image
APP_CFLAGS = $(shell pkg-config --cflags $(APP_PKGS)) \
    -Wall -Wextra -Werror -std=c11 -g -Iinclude
APP_LDLIBS = $(shell pkg-config --libs $(APP_PKGS)) -lm -fopenmp


CUTTING_SRC = \
	src/letter_cutting/cutting_main.c \
	src/letter_cutting/cutting_letters.c \
	src/letter_cutting/layout.c \
	src/letter_cutting/cutting_tools.c

SOLVER_SRC = \
	src/solve/solver.c

LEARN_SRC = \
	src/network/learn.c \
	src/network/test.c \
	src/network/matrix.c

TRAIN_SRC = \
	src/network/training.c \
	src/network/learn.c \
	src/network/matrix.c

APP_SRC = \
	src/app/main_app.c \
	src/app/gui/app.c \
	src/app/gui/layout.c \
	src/app/gui/callbacks.c \
	src/app/gui/clean_storage.c \
	src/app/gui/image_view.c \
	src/image_processing/auto_rotation.c \
	src/network/learn.c \
	src/network/matrix.c \
	src/network/predict.c \
	src/network/resolution.c

IMGPROC_SRC = src/image_processing/image_processing.c

CUTTING_OBJ = $(CUTTING_SRC:src/%.c=obj/%.o)
IMGPROC_OBJ = $(IMGPROC_SRC:src/%.c=obj/%.o)
SOLVER_OBJ  = $(SOLVER_SRC:src/%.c=obj/%.o)
LEARN_OBJ   = $(LEARN_SRC:src/%.c=obj/%.o)
APP_OBJ     = $(APP_SRC:src/%.c=obj/%.o)


all: learn main training

learn: $(LEARN_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ -lm

training: $(TRAIN_SRC)
	$(CC) -Wall -Wextra -O3 -fopenmp -Iinclude -o $@ $^ -lm

cutting: $(CUTTING_OBJ) $(IMGPROC_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS) -lm

main: $(APP_OBJ) $(CUTTING_OBJ) $(IMGPROC_OBJ) $(SOLVER_OBJ)
	$(CC) -o $@ $^ $(APP_LDLIBS)


obj/app/%.o: src/app/%.c
	mkdir -p $(dir $@)
	$(CC) $(APP_CFLAGS) -c $< -o $@


obj/%.o: src/%.c
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@


clean:
	rm -f learn cutting main training
	rm -rf obj
	rm -f image/image_storage/*.png
	rm -f image/image_storage/grid/*.png
	rm -f image/image_storage/word/*.png

.PHONY: all clean