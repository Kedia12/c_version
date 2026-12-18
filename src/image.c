#include <stdio.h>
#include <stdlib.h>

#include "image.h"


/* ============================================================
   LOAD IMAGE FROM TXT FILE
   ============================================================ */

int load_image(const char *filepath, Image *image)
{
    FILE *file =
        fopen(filepath, "r");


    if (file == NULL)
    {
        printf(
            "Error opening %s\n",
            filepath
        );

        return 0;
    }


    /* ========================================================
       READ HEADER
       ======================================================== */

    if (fscanf(
            file,
            "%d %d %d",
            &image->width,
            &image->height,
            &image->channels) != 3)
    {
        printf(
            "Invalid image header in %s\n",
            filepath
        );

        fclose(file);

        return 0;
    }


    if (image->channels != 3)
    {
        printf(
            "Image is not RGB: %s\n",
            filepath
        );

        fclose(file);

        return 0;
    }


    int total_pixels =
        image->width *
        image->height;


    /* ========================================================
       ALLOCATE RGB MATRICES
       ======================================================== */

    image->red =
        malloc(
            total_pixels *
            sizeof(int)
        );


    image->green =
        malloc(
            total_pixels *
            sizeof(int)
        );


    image->blue =
        malloc(
            total_pixels *
            sizeof(int)
        );


    if (image->red == NULL ||
        image->green == NULL ||
        image->blue == NULL)
    {
        printf(
            "Memory allocation error\n"
        );


        free(image->red);
        free(image->green);
        free(image->blue);

        fclose(file);

        return 0;
    }


    /* ========================================================
       READ RED MATRIX
       ======================================================== */

    for (int i = 0;
         i < total_pixels;
         i++)
    {
        if (fscanf(
                file,
                "%d",
                &image->red[i]) != 1)
        {
            printf(
                "Error reading RED matrix\n"
            );


            free_image(image);

            fclose(file);

            return 0;
        }
    }


    /* ========================================================
       READ GREEN MATRIX
       ======================================================== */

    for (int i = 0;
         i < total_pixels;
         i++)
    {
        if (fscanf(
                file,
                "%d",
                &image->green[i]) != 1)
        {
            printf(
                "Error reading GREEN matrix\n"
            );


            free_image(image);

            fclose(file);

            return 0;
        }
    }


    /* ========================================================
       READ BLUE MATRIX
       ======================================================== */

    for (int i = 0;
         i < total_pixels;
         i++)
    {
        if (fscanf(
                file,
                "%d",
                &image->blue[i]) != 1)
        {
            printf(
                "Error reading BLUE matrix\n"
            );


            free_image(image);

            fclose(file);

            return 0;
        }
    }


    fclose(file);


    return 1;
}


/* ============================================================
   FREE IMAGE MEMORY
   ============================================================ */

void free_image(Image *image)
{
    free(image->red);

    free(image->green);

    free(image->blue);


    image->red = NULL;

    image->green = NULL;

    image->blue = NULL;
}
