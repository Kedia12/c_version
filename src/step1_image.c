#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <limits.h>

#define MAX_IMAGES 100
#define HIST_SIZE 64
#define MAX_OBJECTS 500

#define COLOR_NONE  0
#define COLOR_RED   1
#define COLOR_GREEN 2
#define COLOR_BLUE  3

/* ============================================================
   CONFIGURATION - COLOR THRESHOLDS
   ============================================================ */

#define RED_MIN_R 150
#define RED_MAX_G 120
#define RED_MAX_B 120

#define GREEN_MIN_G 100
#define GREEN_MAX_R 140
#define GREEN_MAX_B 140

#define BLUE_MIN_B 120
#define BLUE_MAX_R 120
#define BLUE_MAX_G 160

/* Minimum difference between dominant color and other channels */
#define RED_DOMINANCE 30
#define GREEN_DOMINANCE 20
#define BLUE_DOMINANCE_R 30
#define BLUE_DOMINANCE_G 20

/* Ignore very small detected regions */
#define MIN_OBJECT_PIXELS 30

/* Merge nearby pieces of the same physical object */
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

    int center_x;
    int center_y;

    int width;
    int height;

} Object;


/* ============================================================
   CHECK IF FILE IS .TXT
   ============================================================ */

int is_txt_file(const char *filename)
{
    int length = strlen(filename);

    if (length < 4)
    {
        return 0;
    }

    return strcmp(filename + length - 4, ".txt") == 0;
}


/* ============================================================
   RETURN COLOR NAME
   ============================================================ */

const char *color_name(int color)
{
    if (color == COLOR_RED)
    {
        return "RED";
    }

    if (color == COLOR_GREEN)
    {
        return "GREEN";
    }

    if (color == COLOR_BLUE)
    {
        return "BLUE";
    }

    return "UNKNOWN";
}


/* ============================================================
   DETECT COLOR OF ONE PIXEL
   ============================================================ */

int detect_color(int R, int G, int B)
{
    /* --------------------------------------------------------
       RED PIXEL
       -------------------------------------------------------- */

    if (R > RED_MIN_R &&
        G < RED_MAX_G &&
        B < RED_MAX_B &&
        R > G + RED_DOMINANCE &&
        R > B + RED_DOMINANCE)
    {
        return COLOR_RED;
    }


    /* --------------------------------------------------------
       GREEN PIXEL
       -------------------------------------------------------- */

    if (G > GREEN_MIN_G &&
        R < GREEN_MAX_R &&
        B < GREEN_MAX_B &&
        G > R + GREEN_DOMINANCE &&
        G > B + GREEN_DOMINANCE)
    {
        return COLOR_GREEN;
    }


    /* --------------------------------------------------------
       BLUE PIXEL
       -------------------------------------------------------- */

    if (B > BLUE_MIN_B &&
        R < BLUE_MAX_R &&
        G < BLUE_MAX_G &&
        B > R + BLUE_DOMINANCE_R &&
        B > G + BLUE_DOMINANCE_G)
    {
        return COLOR_BLUE;
    }


    return COLOR_NONE;
}


/* ============================================================
   CHARACTERIZE OBJECT SIZE
   ============================================================ */

const char *object_size(int pixel_count, int total_pixels)
{
    double percentage =
        ((double)pixel_count / total_pixels) * 100.0;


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

const char *estimate_shape(Object object)
{
    if (object.width <= 0 ||
        object.height <= 0)
    {
        return "UNKNOWN";
    }


    double aspect_ratio =
        (double)object.width /
        object.height;


    double box_area =
        object.width *
        object.height;


    double occupancy =
        object.pixel_count /
        box_area;


    /*
       SIMPLE HEURISTIC:
       NOT ADVANCED COMPUTER VISION
    */


    if (aspect_ratio > 0.85 &&
        aspect_ratio < 1.15)
    {
        if (occupancy > 0.90)
        {
            return "SQUARE-LIKE";
        }


        if (occupancy > 0.55)
        {
            return "CIRCLE-LIKE";
        }


        return "COMPACT / IRREGULAR";
    }


    if (occupancy > 0.70)
    {
        return "RECTANGLE-LIKE";
    }


    return "IRREGULAR";
}


/* ============================================================
   FINALIZE OBJECT GEOMETRY
   ============================================================ */

void finalize_object(Object *object)
{
    object->width =
        object->xmax -
        object->xmin + 1;


    object->height =
        object->ymax -
        object->ymin + 1;


    /* CENTER OF THE BOUNDING BOX */

    object->center_x =
        (object->xmin +
         object->xmax) / 2;


    object->center_y =
        (object->ymin +
         object->ymax) / 2;
}


/* ============================================================
   HISTOGRAM DIFFERENCE
   ============================================================ */

int compare_histograms(int histogram1[HIST_SIZE],
                       int histogram2[HIST_SIZE])
{
    int total_difference = 0;


    for (int i = 0;
         i < HIST_SIZE;
         i++)
    {
        int difference =
            histogram1[i] -
            histogram2[i];


        if (difference < 0)
        {
            difference = -difference;
        }


        total_difference += difference;
    }


    return total_difference;
}


/* ============================================================
   HISTOGRAM INTERSECTION
   ============================================================ */

int histogram_intersection(int histogram1[HIST_SIZE],
                           int histogram2[HIST_SIZE])
{
    int intersection = 0;


    for (int i = 0;
         i < HIST_SIZE;
         i++)
    {
        if (histogram1[i] <
            histogram2[i])
        {
            intersection +=
                histogram1[i];
        }
        else
        {
            intersection +=
                histogram2[i];
        }
    }


    return intersection;
}


/* ============================================================
   FIND ONE CONNECTED COMPONENT USING BFS
   ============================================================ */

Object find_connected_object(
    int start,
    int target_color,
    int width,
    int height,
    int *red,
    int *green,
    int *blue,
    int *visited,
    int *queue)
{
    int front = 0;
    int back = 0;


    Object object;


    /* --------------------------------------------------------
       INITIALIZE OBJECT
       -------------------------------------------------------- */

    object.pixel_count = 0;

    object.xmin = width;
    object.xmax = -1;

    object.ymin = height;
    object.ymax = -1;

    object.center_x = 0;
    object.center_y = 0;

    object.width = 0;
    object.height = 0;


    /* --------------------------------------------------------
       START BFS
       -------------------------------------------------------- */

    queue[back++] = start;

    visited[start] = 1;


    while (front < back)
    {
        int index =
            queue[front++];


        int x =
            index % width;


        int y =
            index / width;


        object.pixel_count++;


        /* ----------------------------------------------------
           UPDATE BOUNDING BOX
           ---------------------------------------------------- */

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


        /* ----------------------------------------------------
           CHECK FOUR DIRECT NEIGHBOURS
           ---------------------------------------------------- */

        int neighbours[4];

        int neighbour_count = 0;


        /* LEFT */

        if (x > 0)
        {
            neighbours[neighbour_count++] =
                index - 1;
        }


        /* RIGHT */

        if (x < width - 1)
        {
            neighbours[neighbour_count++] =
                index + 1;
        }


        /* UP */

        if (y > 0)
        {
            neighbours[neighbour_count++] =
                index - width;
        }


        /* DOWN */

        if (y < height - 1)
        {
            neighbours[neighbour_count++] =
                index + width;
        }


        /* ----------------------------------------------------
           TEST NEIGHBOURS
           ---------------------------------------------------- */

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


            int neighbour_color =
                detect_color(
                    red[neighbour],
                    green[neighbour],
                    blue[neighbour]
                );


            if (neighbour_color ==
                target_color)
            {
                visited[neighbour] = 1;


                queue[back++] =
                    neighbour;
            }
        }
    }


    finalize_object(&object);


    return object;
}


/* ============================================================
   CHECK IF TWO OBJECTS ARE CLOSE
   ============================================================ */

int objects_are_close(Object a,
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
       CONSIDER THEM PART OF SAME OBJECT
    */

    if (horizontal_gap <= MERGE_DISTANCE &&
        vertical_gap <= MERGE_DISTANCE)
    {
        return 1;
    }


    return 0;
}


/* ============================================================
   MERGE TWO OBJECTS
   ============================================================ */

Object merge_two_objects(Object a,
                         Object b)
{
    Object merged;


    /* ADD REAL DETECTED PIXELS */

    merged.pixel_count =
        a.pixel_count +
        b.pixel_count;


    /* UNION OF BOUNDING BOXES */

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


    finalize_object(&merged);


    return merged;
}


/* ============================================================
   MERGE NEARBY OBJECTS
   ============================================================ */

void merge_nearby_objects(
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
                    /* MERGE J INTO I */

                    objects[i] =
                        merge_two_objects(
                            objects[i],
                            objects[j]
                        );


                    /* REMOVE J FROM ARRAY */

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
                       RESTART BECAUSE THE MERGED
                       OBJECT MAY NOW BE CLOSE
                       TO ANOTHER OBJECT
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
   DETECT ALL OBJECTS OF ONE COLOR
   ============================================================ */

int detect_objects(
    int target_color,
    int width,
    int height,
    int *red,
    int *green,
    int *blue,
    FILE *result_file)
{
    int total_pixels =
        width * height;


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
       FIND ALL CONNECTED COMPONENTS
       ======================================================== */

    for (int i = 0;
         i < total_pixels;
         i++)
    {
        if (visited[i])
        {
            continue;
        }


        int color =
            detect_color(
                red[i],
                green[i],
                blue[i]
            );


        if (color != target_color)
        {
            continue;
        }


        Object object =
            find_connected_object(
                i,
                target_color,
                width,
                height,
                red,
                green,
                blue,
                visited,
                queue
            );


        /* ----------------------------------------------------
           REMOVE VERY SMALL NOISE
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
       MERGE NEARBY COMPONENTS
       ======================================================== */

    merge_nearby_objects(
        objects,
        &object_count
    );


    /* ========================================================
       SAVE FINAL OBJECTS
       ======================================================== */

    fprintf(
        result_file,
        "\n============================================\n"
    );


    fprintf(
        result_file,
        "%s OBJECTS\n",
        color_name(target_color)
    );


    fprintf(
        result_file,
        "============================================\n"
    );


    for (int i = 0;
         i < object_count;
         i++)
    {
        Object object =
            objects[i];


        fprintf(
            result_file,
            "\nOBJECT %d\n",
            i + 1
        );


        fprintf(
            result_file,
            "Color : %s\n",
            color_name(target_color)
        );


        fprintf(
            result_file,
            "Pixels : %d\n",
            object.pixel_count
        );


        fprintf(
            result_file,
            "Size : %s\n",
            object_size(
                object.pixel_count,
                total_pixels
            )
        );


        fprintf(
            result_file,
            "Estimated shape : %s\n",
            estimate_shape(object)
        );


        fprintf(
            result_file,
            "Bounding box : "
            "xmin=%d xmax=%d "
            "ymin=%d ymax=%d\n",
            object.xmin,
            object.xmax,
            object.ymin,
            object.ymax
        );


        fprintf(
            result_file,
            "Bounding box size : %d x %d\n",
            object.width,
            object.height
        );


        fprintf(
            result_file,
            "Center : (%d, %d)\n",
            object.center_x,
            object.center_y
        );
    }


    fprintf(
        result_file,
        "\nNumber of %s objects : %d\n",
        color_name(target_color),
        object_count
    );


    free(visited);

    free(queue);


    return object_count;
}


/* ============================================================
   PROCESS ONE IMAGE
   ============================================================ */

int process_image(
    const char *filepath,
    const char *filename,
    int histogram[HIST_SIZE])
{
    FILE *file;

    FILE *histogram_file;

    FILE *object_file;


    int width;
    int height;
    int channels;


    char histogram_path[512];

    char object_path[512];


    /* ========================================================
       OPEN IMAGE
       ======================================================== */

    file =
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
            &width,
            &height,
            &channels) != 3)
    {
        printf(
            "Invalid image header\n"
        );


        fclose(file);


        return 0;
    }


    if (channels != 3)
    {
        printf(
            "Image is not RGB\n"
        );


        fclose(file);


        return 0;
    }


    int total_pixels =
        width * height;


    /* ========================================================
       ALLOCATE RGB MATRICES
       ======================================================== */

    int *red =
        malloc(
            total_pixels *
            sizeof(int)
        );


    int *green =
        malloc(
            total_pixels *
            sizeof(int)
        );


    int *blue =
        malloc(
            total_pixels *
            sizeof(int)
        );


    if (red == NULL ||
        green == NULL ||
        blue == NULL)
    {
        printf(
            "Memory allocation error\n"
        );


        free(red);

        free(green);

        free(blue);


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
                &red[i]) != 1)
        {
            printf(
                "Error reading RED matrix\n"
            );


            free(red);
            free(green);
            free(blue);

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
                &green[i]) != 1)
        {
            printf(
                "Error reading GREEN matrix\n"
            );


            free(red);
            free(green);
            free(blue);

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
                &blue[i]) != 1)
        {
            printf(
                "Error reading BLUE matrix\n"
            );


            free(red);
            free(green);
            free(blue);

            fclose(file);

            return 0;
        }
    }


    fclose(file);


    /* ========================================================
       INITIALIZE HISTOGRAM
       ======================================================== */

    for (int i = 0;
         i < HIST_SIZE;
         i++)
    {
        histogram[i] = 0;
    }


    /* ========================================================
       QUANTIFICATION + HISTOGRAM
       ======================================================== */

    for (int i = 0;
         i < total_pixels;
         i++)
    {
        /*
           KEEP 2 MOST SIGNIFICANT BITS
           OF EACH RGB COMPONENT
        */

        int r2 =
            red[i] >> 6;


        int g2 =
            green[i] >> 6;


        int b2 =
            blue[i] >> 6;


        /*
           BUILD 6-BIT VALUE:

           R1 R2 G1 G2 B1 B2

           RESULT BETWEEN 0 AND 63
        */

        int quantized_value =
            (r2 << 4) |
            (g2 << 2) |
            b2;


        histogram[quantized_value]++;
    }


    /* ========================================================
       SAVE HISTOGRAM
       ======================================================== */

    snprintf(
        histogram_path,
        sizeof(histogram_path),
        "results/%s_histogram.txt",
        filename
    );


    histogram_file =
        fopen(
            histogram_path,
            "w"
        );


    if (histogram_file != NULL)
    {
        fprintf(
            histogram_file,
            "HISTOGRAM FOR %s\n\n",
            filename
        );


        for (int i = 0;
             i < HIST_SIZE;
             i++)
        {
            fprintf(
                histogram_file,
                "Value %d : %d pixels\n",
                i,
                histogram[i]
            );
        }


        fclose(
            histogram_file
        );
    }


    /* ========================================================
       DETECT + LOCALIZE OBJECTS
       ======================================================== */

    snprintf(
        object_path,
        sizeof(object_path),
        "results/%s_objects.txt",
        filename
    );


    object_file =
        fopen(
            object_path,
            "w"
        );


    if (object_file != NULL)
    {
        fprintf(
            object_file,
            "OBJECT DETECTION FOR %s\n",
            filename
        );


        fprintf(
            object_file,
            "Image size : %d x %d\n",
            width,
            height
        );


        detect_objects(
            COLOR_RED,
            width,
            height,
            red,
            green,
            blue,
            object_file
        );


        detect_objects(
            COLOR_GREEN,
            width,
            height,
            red,
            green,
            blue,
            object_file
        );


        detect_objects(
            COLOR_BLUE,
            width,
            height,
            red,
            green,
            blue,
            object_file
        );


        fclose(
            object_file
        );
    }


    printf(
        "Processed : %s\n",
        filename
    );


    printf(
        "Histogram : %s\n",
        histogram_path
    );


    printf(
        "Objects   : %s\n",
        object_path
    );


    /* ========================================================
       FREE RGB MEMORY
       ======================================================== */

    free(red);

    free(green);

    free(blue);


    return 1;
}


/* ============================================================
   MAIN PROGRAM
   ============================================================ */

int main(void)
{
    DIR *folder;

    struct dirent *entry;


    char filenames[MAX_IMAGES][256];


    int histograms[MAX_IMAGES][HIST_SIZE];


    int image_count = 0;


    /* ========================================================
       OPEN IMAGE DIRECTORY
       ======================================================== */

    folder =
        opendir("images");


    if (folder == NULL)
    {
        printf(
            "Error opening images folder\n"
        );


        return 1;
    }


    printf(
        "============================================\n"
    );


    printf(
        "IMAGE PROCESSING\n"
    );


    printf(
        "============================================\n"
    );


    /* ========================================================
       PROCESS ALL TXT IMAGES
       ======================================================== */

    while ((entry =
                readdir(folder)) != NULL)
    {
        if (!is_txt_file(
                entry->d_name))
        {
            continue;
        }


        if (image_count >=
            MAX_IMAGES)
        {
            break;
        }


        char filepath[512];

        char image_name[256];


        snprintf(
            filepath,
            sizeof(filepath),
            "images/%s",
            entry->d_name
        );


        strcpy(
            image_name,
            entry->d_name
        );


        /*
           REMOVE ".txt"
           FROM IMAGE NAME
        */

        char *extension =
            strrchr(
                image_name,
                '.'
            );


        if (extension != NULL)
        {
            *extension = '\0';
        }


        if (process_image(
                filepath,
                image_name,
                histograms[image_count]))
        {
            strcpy(
                filenames[image_count],
                image_name
            );


            image_count++;
        }
    }


    closedir(folder);


    /* ========================================================
       COMPARE HISTOGRAMS
       ======================================================== */

    FILE *comparison_file =
        fopen(
            "results/comparisons.txt",
            "w"
        );


    int minimum_difference =
        INT_MAX;


    int maximum_intersection =
        -1;


    char difference_image1[256] = "";

    char difference_image2[256] = "";


    char intersection_image1[256] = "";

    char intersection_image2[256] = "";


    for (int i = 0;
         i < image_count;
         i++)
    {
        for (int j = i + 1;
             j < image_count;
             j++)
        {
            int difference =
                compare_histograms(
                    histograms[i],
                    histograms[j]
                );


            int intersection =
                histogram_intersection(
                    histograms[i],
                    histograms[j]
                );


            if (comparison_file != NULL)
            {
                fprintf(
                    comparison_file,
                    "%s vs %s : "
                    "difference = %d, "
                    "intersection = %d\n",
                    filenames[i],
                    filenames[j],
                    difference,
                    intersection
                );
            }


            if (difference <
                minimum_difference)
            {
                minimum_difference =
                    difference;


                strcpy(
                    difference_image1,
                    filenames[i]
                );


                strcpy(
                    difference_image2,
                    filenames[j]
                );
            }


            if (intersection >
                maximum_intersection)
            {
                maximum_intersection =
                    intersection;


                strcpy(
                    intersection_image1,
                    filenames[i]
                );


                strcpy(
                    intersection_image2,
                    filenames[j]
                );
            }
        }
    }


    /* ========================================================
       SAVE FINAL COMPARISON RESULTS
       ======================================================== */

    if (comparison_file != NULL)
    {
        fprintf(
            comparison_file,
            "\nMOST SIMILAR BY DIFFERENCE\n"
        );


        fprintf(
            comparison_file,
            "%s and %s\n",
            difference_image1,
            difference_image2
        );


        fprintf(
            comparison_file,
            "Difference : %d\n",
            minimum_difference
        );


        fprintf(
            comparison_file,
            "\nMOST SIMILAR BY INTERSECTION\n"
        );


        fprintf(
            comparison_file,
            "%s and %s\n",
            intersection_image1,
            intersection_image2
        );


        fprintf(
            comparison_file,
            "Intersection : %d\n",
            maximum_intersection
        );


        fclose(
            comparison_file
        );
    }


    /* ========================================================
       FINAL TERMINAL RESULTS
       ======================================================== */

    printf(
        "\n============================================\n"
    );


    printf(
        "%d IMAGES PROCESSED\n",
        image_count
    );


    printf(
        "============================================\n"
    );


    printf(
        "MOST SIMILAR BY DIFFERENCE:\n"
    );


    printf(
        "%s and %s : %d\n",
        difference_image1,
        difference_image2,
        minimum_difference
    );


    printf(
        "\nMOST SIMILAR BY INTERSECTION:\n"
    );


    printf(
        "%s and %s : %d\n",
        intersection_image1,
        intersection_image2,
        maximum_intersection
    );


    return 0;
}
