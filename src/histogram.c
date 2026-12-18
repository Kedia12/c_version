#include <stdio.h>

#include "histogram.h"


/* ============================================================
   CALCULATE QUANTIZED HISTOGRAM
   ============================================================ */

void calculate_histogram(
    const Image *image,
    int histogram[HIST_SIZE])
{
    int total_pixels =
        image->width *
        image->height;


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
       QUANTIFICATION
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
            image->red[i] >> 6;


        int g2 =
            image->green[i] >> 6;


        int b2 =
            image->blue[i] >> 6;


        /*
           BUILD 6-BIT VALUE:

           R1 R2 G1 G2 B1 B2

           VALUE BETWEEN 0 AND 63
        */

        int quantized_value =
            (r2 << 4) |
            (g2 << 2) |
            b2;


        histogram[quantized_value]++;
    }
}


/* ============================================================
   SAVE HISTOGRAM
   ============================================================ */

int save_histogram(
    const char *filename,
    int histogram[HIST_SIZE])
{
    char path[512];


    snprintf(
        path,
        sizeof(path),
        "results/%s_histogram.txt",
        filename
    );


    FILE *file =
        fopen(path, "w");


    if (file == NULL)
    {
        return 0;
    }


    fprintf(
        file,
        "HISTOGRAM FOR %s\n\n",
        filename
    );


    for (int i = 0;
         i < HIST_SIZE;
         i++)
    {
        fprintf(
            file,
            "Value %d : %d pixels\n",
            i,
            histogram[i]
        );
    }


    fclose(file);


    return 1;
}


/* ============================================================
   HISTOGRAM DIFFERENCE
   ============================================================ */

int compare_histograms(
    int histogram1[HIST_SIZE],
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

int histogram_intersection(
    int histogram1[HIST_SIZE],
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
