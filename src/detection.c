#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "detection.h"


#define MAX_OBJECTS 500

#define MIN_OBJECT_PIXELS 30

#define MERGE_DISTANCE 5


/* ============================================================
   OBJECT STRUCTURE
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

} Object;


/* ============================================================
   CHECK IF VALUE IS INSIDE CONFIGURED RANGE
   ============================================================ */

static int value_in_range(
    int value,
    ValueRange range)
{
    return
        value >= range.min &&
        value <= range.max;
}


/* ============================================================
   DETECT CONFIGURED COLOR INDEX
   ============================================================ */

/*
   RETURN:
   0,1,2,... = index of configured color
   -1        = pixel does not match any configured color
*/

static int detect_color_index(
    int R,
    int G,
    int B,
    const ImageProcessingConfig_t *config)
{
    for (size_t i = 0;
         i < config->color_ranges.count;
         i++)
    {
        ColorRange_t *color =
            &config->color_ranges.items[i];


        if (
            value_in_range(
                R,
                color->red_value_range
            )
            &&
            value_in_range(
                G,
                color->green_value_range
            )
            &&
            value_in_range(
                B,
                color->blue_value_range
            )
        )
        {
            return (int)i;
        }
    }


    return -1;
}


/* ============================================================
   CHARACTERIZE OBJECT SIZE
   ============================================================ */

static const char *object_size(
    int pixel_count,
    int total_pixels)
{
    double percentage =
        ((double)pixel_count /
         total_pixels) * 100.0;


    if (percentage < 2.0)
    {
        return "SMALL";
    }


    if (percentage < 10.0)
    {
        return "MEDIUM";
    }


    return "LARGE";
}


/* ============================================================
   ESTIMATE SIMPLE SHAPE
   ============================================================ */

static const char *estimate_shape(
    Object object)
{
    /*
       IMPORTANT:

       THIS IS A SIMPLE HEURISTIC.

       IT DOES NOT PERFORM ADVANCED
       GEOMETRIC SHAPE RECOGNITION.
    */


    if (object.width <= 0 ||
        object.height <= 0)
    {
        return "UNKNOWN";
    }


    /* --------------------------------------------------------
       WIDTH / HEIGHT
       -------------------------------------------------------- */

    double aspect_ratio =
        (double)object.width /
        object.height;


    /* --------------------------------------------------------
       HOW MUCH OF THE BOUNDING BOX IS FILLED
       -------------------------------------------------------- */

    double box_area =
        (double)object.width *
        object.height;


    double occupancy =
        object.pixel_count /
        box_area;


    /*
       WIDTH ≈ HEIGHT
    */

    if (aspect_ratio > 0.85 &&
        aspect_ratio < 1.15)
    {
        /*
           ALMOST ALL BOUNDING BOX FILLED
        */

        if (occupancy > 0.90)
        {
            return "SQUARE-LIKE";
        }


        /*
           ROUND / COMPACT OBJECT
        */

        if (occupancy > 0.55)
        {
            return "CIRCLE-LIKE";
        }


        return "COMPACT / IRREGULAR";
    }


    /*
       RECTANGULAR OBJECT:
       WIDTH AND HEIGHT DIFFER,
       BUT BOUNDING BOX IS WELL FILLED
    */

    if (occupancy > 0.70)
    {
        return "RECTANGLE-LIKE";
    }


    /*
       OBJECT DOES NOT MATCH
       OUR SIMPLE GEOMETRIC RULES
    */

    return "IRREGULAR";
}


/* ============================================================
   FINALIZE OBJECT GEOMETRY
   ============================================================ */

static void finalize_object(
    Object *object)
{
    /* --------------------------------------------------------
       BOUNDING BOX DIMENSIONS
       -------------------------------------------------------- */

    object->width =
        object->xmax -
        object->xmin + 1;


    object->height =
        object->ymax -
        object->ymin + 1;


    /* --------------------------------------------------------
       CENTER OF BOUNDING BOX
       -------------------------------------------------------- */

    object->center_x =
        (object->xmin +
         object->xmax) / 2;


    object->center_y =
        (object->ymin +
         object->ymax) / 2;


    /* --------------------------------------------------------
       ASPECT RATIO
       -------------------------------------------------------- */

    if (object->height > 0)
    {
        object->aspect_ratio =
            (double)object->width /
            object->height;
    }
    else
    {
        object->aspect_ratio = 0.0;
    }


    /* --------------------------------------------------------
       OCCUPANCY
       -------------------------------------------------------- */

    int box_area =
        object->width *
        object->height;


    if (box_area > 0)
    {
        object->occupancy =
            (double)object->pixel_count /
            box_area;
    }
    else
    {
        object->occupancy = 0.0;
    }
}


/* ============================================================
   FIND ONE CONNECTED COMPONENT USING BFS
   ============================================================ */

static Object find_connected_object(
    int start,
    int target_color_index,
    const Image *image,
    const ImageProcessingConfig_t *config,
    int *visited,
    int *queue)
{
    int front = 0;
    int back = 0;


    Object object =
        {0};


    object.xmin =
        image->width;


    object.xmax = -1;


    object.ymin =
        image->height;


    object.ymax = -1;


    /* --------------------------------------------------------
       START BFS
       -------------------------------------------------------- */

    queue[back++] =
        start;


    visited[start] = 1;


    while (front < back)
    {
        int index =
            queue[front++];


        int x =
            index %
            image->width;


        int y =
            index /
            image->width;


        object.pixel_count++;


        /* ====================================================
           UPDATE BOUNDING BOX
           ==================================================== */

        if (x < object.xmin)
        {
            object.xmin = x;
        }


        if (x > object.xmax)
        {
            object.xmax = x;
        }


        if (y < object.ymin)
        {
            object.ymin = y;
        }


        if (y > object.ymax)
        {
            object.ymax = y;
        }


        /* ====================================================
           FOUR DIRECT NEIGHBOURS
           ==================================================== */

        int neighbours[4];

        int neighbour_count = 0;


        /* LEFT */

        if (x > 0)
        {
            neighbours[neighbour_count++] =
                index - 1;
        }


        /* RIGHT */

        if (x < image->width - 1)
        {
            neighbours[neighbour_count++] =
                index + 1;
        }


        /* UP */

        if (y > 0)
        {
            neighbours[neighbour_count++] =
                index -
                image->width;
        }


        /* DOWN */

        if (y < image->height - 1)
        {
            neighbours[neighbour_count++] =
                index +
                image->width;
        }


        /* ====================================================
           CHECK NEIGHBOURS
           ==================================================== */

        for (int n = 0;
             n < neighbour_count;
             n++)
        {
            int neighbour =
                neighbours[n];


            if (visited[neighbour])
            {
                continue;
            }


            int neighbour_color_index =
                detect_color_index(
                    image->red[neighbour],
                    image->green[neighbour],
                    image->blue[neighbour],
                    config
                );


            /*
               SAME CONFIGURED COLOR
               => SAME CONNECTED COMPONENT
            */

            if (neighbour_color_index ==
                target_color_index)
            {
                visited[neighbour] = 1;


                queue[back++] =
                    neighbour;
            }
        }
    }


    finalize_object(
        &object
    );


    return object;
}


/* ============================================================
   CHECK IF TWO COMPONENTS ARE CLOSE
   ============================================================ */

static int objects_are_close(
    Object a,
    Object b)
{
    int horizontal_gap = 0;

    int vertical_gap = 0;


    /* --------------------------------------------------------
       HORIZONTAL GAP
       -------------------------------------------------------- */

    if (a.xmax < b.xmin)
    {
        horizontal_gap =
            b.xmin -
            a.xmax - 1;
    }
    else if (b.xmax < a.xmin)
    {
        horizontal_gap =
            a.xmin -
            b.xmax - 1;
    }


    /* --------------------------------------------------------
       VERTICAL GAP
       -------------------------------------------------------- */

    if (a.ymax < b.ymin)
    {
        vertical_gap =
            b.ymin -
            a.ymax - 1;
    }
    else if (b.ymax < a.ymin)
    {
        vertical_gap =
            a.ymin -
            b.ymax - 1;
    }


    /*
       IF BOTH GAPS ARE SMALL,
       CONSIDER COMPONENTS PART
       OF THE SAME PHYSICAL OBJECT
    */

    return
        horizontal_gap <= MERGE_DISTANCE &&
        vertical_gap <= MERGE_DISTANCE;
}


/* ============================================================
   MERGE TWO OBJECTS
   ============================================================ */

static Object merge_two_objects(
    Object a,
    Object b)
{
    Object merged =
        {0};


    /* --------------------------------------------------------
       TOTAL DETECTED PIXELS
       -------------------------------------------------------- */

    merged.pixel_count =
        a.pixel_count +
        b.pixel_count;


    /* --------------------------------------------------------
       UNION OF BOUNDING BOXES
       -------------------------------------------------------- */

    merged.xmin =
        (a.xmin < b.xmin)
        ? a.xmin
        : b.xmin;


    merged.xmax =
        (a.xmax > b.xmax)
        ? a.xmax
        : b.xmax;


    merged.ymin =
        (a.ymin < b.ymin)
        ? a.ymin
        : b.ymin;


    merged.ymax =
        (a.ymax > b.ymax)
        ? a.ymax
        : b.ymax;


    finalize_object(
        &merged
    );


    return merged;
}


/* ============================================================
   MERGE NEARBY OBJECTS OF SAME COLOR
   ============================================================ */

static void merge_nearby_objects(
    Object objects[MAX_OBJECTS],
    int *object_count)
{
    int changed = 1;


    /*
       REPEAT UNTIL NO MORE OBJECTS
       CAN BE MERGED
    */

    while (changed)
    {
        changed = 0;


        for (int i = 0;
             i < *object_count;
             i++)
        {
            for (int j = i + 1;
                 j < *object_count;
                 j++)
            {
                if (objects_are_close(
                        objects[i],
                        objects[j]))
                {
                    /* ----------------------------------------
                       MERGE OBJECT J INTO OBJECT I
                       ---------------------------------------- */

                    objects[i] =
                        merge_two_objects(
                            objects[i],
                            objects[j]
                        );


                    /* ----------------------------------------
                       REMOVE OBJECT J
                       ---------------------------------------- */

                    for (int k = j;
                         k < *object_count - 1;
                         k++)
                    {
                        objects[k] =
                            objects[k + 1];
                    }


                    (*object_count)--;


                    changed = 1;


                    /*
                       RESTART BECAUSE THE BIGGER
                       MERGED OBJECT MAY NOW BE
                       CLOSE TO ANOTHER COMPONENT
                    */

                    break;
                }
            }


            if (changed)
            {
                break;
            }
        }
    }
}


/* ============================================================
   WRITE ONE OBJECT RESULT
   ============================================================ */

static void write_object_result(
    FILE *file,
    int object_number,
    Object object,
    const char *color_name,
    int total_pixels,
    const ImageProcessingConfig_t *config)
{
    fprintf(
        file,
        "\n--------------------------------------------\n"
    );


    fprintf(
        file,
        "OBJECT %d\n",
        object_number
    );


    fprintf(
        file,
        "--------------------------------------------\n"
    );


    /* ========================================================
       COLOR
       ======================================================== */

    if (config->object_detection.detect_color)
    {
        fprintf(
            file,
            "Color              : %s\n",
            color_name
        );
    }


    /* ========================================================
       PIXELS
       ======================================================== */

    fprintf(
        file,
        "Detected pixels    : %d\n",
        object.pixel_count
    );


    /* ========================================================
       SIZE
       ======================================================== */

    if (config->object_detection.detect_size)
    {
        fprintf(
            file,
            "Size               : %s\n",
            object_size(
                object.pixel_count,
                total_pixels
            )
        );
    }


    /* ========================================================
       SHAPE
       ======================================================== */

    if (config->object_detection.detect_shape &&
        config->shape_detection.enabled)
    {
        fprintf(
            file,
            "Estimated shape    : %s\n",
            estimate_shape(object)
        );


        fprintf(
            file,
            "Aspect ratio       : %.2f\n",
            object.aspect_ratio
        );


        fprintf(
            file,
            "Occupancy          : %.2f\n",
            object.occupancy
        );
    }


    /* ========================================================
       POSITION / LOCALIZATION
       ======================================================== */

    if (config->object_detection.detect_position)
    {
        fprintf(
            file,
            "\nLOCALIZATION\n"
        );


        if (config->localization.return_coordinates)
        {
            fprintf(
                file,
                "Bounding box       : "
                "xmin=%d xmax=%d "
                "ymin=%d ymax=%d\n",
                object.xmin,
                object.xmax,
                object.ymin,
                object.ymax
            );
        }


        if (config->localization.return_dimensions)
        {
            fprintf(
                file,
                "Dimensions         : "
                "%d x %d pixels\n",
                object.width,
                object.height
            );
        }


        if (config->localization.return_center)
        {
            fprintf(
                file,
                "Center             : "
                "(%d, %d)\n",
                object.center_x,
                object.center_y
            );
        }


        if (config->localization.method != NULL)
        {
            fprintf(
                file,
                "Method             : %s\n",
                config->localization.method
            );
        }
    }
}


/* ============================================================
   DETECT ALL OBJECTS FOR ONE CONFIGURED COLOR
   ============================================================ */

static int detect_objects_for_color(
    int target_color_index,
    const Image *image,
    const ImageProcessingConfig_t *config,
    FILE *result_file)
{
    int total_pixels =
        image->width *
        image->height;


    /* ========================================================
       MEMORY FOR BFS
       ======================================================== */

    int *visited =
        calloc(
            total_pixels,
            sizeof(int)
        );


    int *queue =
        malloc(
            total_pixels *
            sizeof(int)
        );


    if (visited == NULL ||
        queue == NULL)
    {
        printf(
            "Memory allocation error\n"
        );


        free(visited);

        free(queue);


        return 0;
    }


    Object objects[MAX_OBJECTS];


    int object_count = 0;


    /* ========================================================
       FIND CONNECTED COMPONENTS
       ======================================================== */

    for (int i = 0;
         i < total_pixels;
         i++)
    {
        if (visited[i])
        {
            continue;
        }


        int color_index =
            detect_color_index(
                image->red[i],
                image->green[i],
                image->blue[i],
                config
            );


        if (color_index !=
            target_color_index)
        {
            continue;
        }


        Object object =
            find_connected_object(
                i,
                target_color_index,
                image,
                config,
                visited,
                queue
            );


        /* ----------------------------------------------------
           REMOVE VERY SMALL REGIONS / NOISE
           ---------------------------------------------------- */

        if (object.pixel_count <
            MIN_OBJECT_PIXELS)
        {
            continue;
        }


        if (object_count <
            MAX_OBJECTS)
        {
            objects[object_count] =
                object;


            object_count++;
        }
    }


    /* ========================================================
       MERGE NEARBY FRAGMENTS
       ======================================================== */

    merge_nearby_objects(
        objects,
        &object_count
    );


    /* ========================================================
       COLOR NAME FROM CONFIG
       ======================================================== */

    const char *name =
        config->color_ranges
              .items[target_color_index]
              .name;


    if (name == NULL)
    {
        name = "UNKNOWN";
    }


    /* ========================================================
       COLOR SECTION
       ======================================================== */

    fprintf(
        result_file,
        "\n============================================\n"
    );


    fprintf(
        result_file,
        "%s OBJECTS\n",
        name
    );


    fprintf(
        result_file,
        "============================================\n"
    );


    /* ========================================================
       WRITE OBJECT DETAILS
       ======================================================== */

    for (int i = 0;
         i < object_count;
         i++)
    {
        write_object_result(
            result_file,
            i + 1,
            objects[i],
            name,
            total_pixels,
            config
        );
    }


    /* ========================================================
       NUMBER OF OBJECTS
       ======================================================== */

    if (config->object_detection.detect_number)
    {
        fprintf(
            result_file,
            "\nNumber of %s objects : %d\n",
            name,
            object_count
        );
    }


    free(visited);

    free(queue);


    return object_count;
}


/* ============================================================
   SAVE OBJECT DETECTION RESULTS FOR ONE IMAGE
   ============================================================ */

int save_object_detection(
    const char *filename,
    const Image *image,
    const ImageProcessingConfig_t *config)
{
    /* ========================================================
       CHECK CONFIGURATION
       ======================================================== */

    if (config == NULL)
    {
        printf(
            "Image processing configuration is NULL\n"
        );


        return 0;
    }


    if (!config->enabled)
    {
        return 1;
    }


    if (!config->object_detection.enabled)
    {
        return 1;
    }


    /* ========================================================
       CREATE RESULT FILE
       ======================================================== */

    char path[512];


    snprintf(
        path,
        sizeof(path),
        "results/%s_objects.txt",
        filename
    );


    FILE *file =
        fopen(
            path,
            "w"
        );


    if (file == NULL)
    {
        printf(
            "Cannot create result file: %s\n",
            path
        );


        return 0;
    }


    /* ========================================================
       GENERAL IMAGE INFORMATION
       ======================================================== */

    fprintf(
        file,
        "============================================\n"
    );


    fprintf(
        file,
        "IMAGE PROCESSING RESULT\n"
    );


    fprintf(
        file,
        "============================================\n\n"
    );


    fprintf(
        file,
        "Image              : %s\n",
        filename
    );


    fprintf(
        file,
        "Width              : %d pixels\n",
        image->width
    );


    fprintf(
        file,
        "Height             : %d pixels\n",
        image->height
    );


    fprintf(
        file,
        "Channels           : %d\n",
        image->channels
    );


    fprintf(
        file,
        "Color space        : %s\n",
        config->color_space != NULL
            ? config->color_space
            : "RGB"
    );


    fprintf(
        file,
        "Quantification bits: %d\n",
        config->quantification_bits
    );


    fprintf(
        file,
        "Configured colors  : %zu\n",
        config->color_ranges.count
    );


    /* ========================================================
       DETECT ALL CONFIGURED COLORS
       ======================================================== */

    int total_objects = 0;


    for (size_t color_index = 0;
         color_index <
         config->color_ranges.count;
         color_index++)
    {
        total_objects +=
            detect_objects_for_color(
                (int)color_index,
                image,
                config,
                file
            );
    }


    /* ========================================================
       FINAL SUMMARY
       ======================================================== */

    fprintf(
        file,
        "\n============================================\n"
    );


    fprintf(
        file,
        "SUMMARY\n"
    );


    fprintf(
        file,
        "============================================\n"
    );


    fprintf(
        file,
        "Total configured colors : %zu\n",
        config->color_ranges.count
    );


    fprintf(
        file,
        "Total detected objects  : %d\n",
        total_objects
    );


    fclose(file);


    return 1;
}
