#ifndef HISTOGRAM_H
#define HISTOGRAM_H

#include "image.h"


#define HIST_SIZE 64


/* ============================================================
   HISTOGRAM FUNCTIONS
   ============================================================ */

void calculate_histogram(
    const Image *image,
    int histogram[HIST_SIZE]
);


int save_histogram(
    const char *filename,
    int histogram[HIST_SIZE]
);


int compare_histograms(
    int histogram1[HIST_SIZE],
    int histogram2[HIST_SIZE]
);


int histogram_intersection(
    int histogram1[HIST_SIZE],
    int histogram2[HIST_SIZE]
);


#endif
