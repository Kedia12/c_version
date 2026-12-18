#ifndef IMAGE_H
#define IMAGE_H

/* ============================================================
   IMAGE STRUCTURE
   ============================================================ */

typedef struct
{
    int width;
    int height;
    int channels;

    int *red;
    int *green;
    int *blue;

} Image;


/* ============================================================
   FUNCTIONS
   ============================================================ */

int load_image(const char *filepath, Image *image);

void free_image(Image *image);


#endif
