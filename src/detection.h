#ifndef DETECTION_H
#define DETECTION_H

#include <stddef.h>

#include "image.h"
#include "image_processing.h"


/* ============================================================
   OBJECT RESULT
   ============================================================ */

typedef struct
{
    int pixel_count;

    int xmin;
    int xmax;

    int ymin;
    int ymax;

    int width;
    int height;

    int center_x;
    int center_y;

    double aspect_ratio;
    double occupancy;

    const char *color_name;
    const char *shape;
    const char *size;

} DetectedObject;


/* ============================================================
   DETECTION FUNCTIONS
   ============================================================ */

/*
 * Detects objects using the configuration contained
 * in ImageProcessingConfig_t and writes a detailed result file.
 */
int save_object_detection(
    const char *filename,
    const Image *image,
    const ImageProcessingConfig_t *config
);


#endif
