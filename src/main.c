#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <limits.h>

#include "image.h"
#include "histogram.h"
#include "detection.h"


#define MAX_IMAGES 100


/* ============================================================
   CHECK IF FILE IS .TXT
   ============================================================ */

static int is_txt_file(
    const char *filename)
{
    int length =
        strlen(filename);


    if (length < 4)
    {
        return 0;
    }


    return strcmp(
        filename + length - 4,
        ".txt"
    ) == 0;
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
       OPEN IMAGES DIRECTORY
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


        snprintf(
            image_name,
            sizeof(image_name),
            "%s",
            entry->d_name
        );


        /* REMOVE .TXT EXTENSION */

        char *extension =
            strrchr(
                image_name,
                '.'
            );


        if (extension != NULL)
        {
            *extension = '\0';
        }


        /* ====================================================
           LOAD IMAGE
           ==================================================== */

        Image image =
            {0};


        if (!load_image(
                filepath,
                &image))
        {
            continue;
        }


        /* ====================================================
           HISTOGRAM
           ==================================================== */

        calculate_histogram(
            &image,
            histograms[image_count]
        );


        save_histogram(
            image_name,
            histograms[image_count]
        );


        /* ====================================================
           OBJECT DETECTION
           ==================================================== */

        save_object_detection(
            image_name,
            &image
        );


        snprintf(
            filenames[image_count],
            sizeof(filenames[image_count]),
            "%s",
            image_name
        );


        printf(
            "Processed : %s\n",
            image_name
        );


        printf(
            "Histogram : results/%s_histogram.txt\n",
            image_name
        );


        printf(
            "Objects   : results/%s_objects.txt\n",
            image_name
        );


        free_image(
            &image
        );


        image_count++;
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


                snprintf(
                    difference_image1,
                    sizeof(difference_image1),
                    "%s",
                    filenames[i]
                );


                snprintf(
                    difference_image2,
                    sizeof(difference_image2),
                    "%s",
                    filenames[j]
                );
            }


            if (intersection >
                maximum_intersection)
            {
                maximum_intersection =
                    intersection;


                snprintf(
                    intersection_image1,
                    sizeof(intersection_image1),
                    "%s",
                    filenames[i]
                );


                snprintf(
                    intersection_image2,
                    sizeof(intersection_image2),
                    "%s",
                    filenames[j]
                );
            }
        }
    }


    /* ========================================================
       SAVE FINAL COMPARISON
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
