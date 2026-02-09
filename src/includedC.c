/*
 * extract_tar.c
 *
 * Simple program to extract the embedded tar data from binary.h
 * and write it to a file for testing/verification.
 *
 * Compilation (after generating binary.h):
 *   gcc -o extract_tar extract_tar.c
 *
 * Usage:
 *   ./extract_tar
 *
 * This will create "extracted.tar" which you can then inspect with:
 *   tar -tvf extracted.tar    # List contents
 *   tar -xvf extracted.tar    # Extract files
 */

#include "binary.h"
#include <stdio.h>
#include <stdlib.h>

int main(void) {
  const char *output_filename = "extracted.tar.gz";

  printf("Embedded Tar Data Extractor\n");
  printf("===========================\n\n");
  printf("Tar data size: %zu bytes\n", binary_tar_size);
  printf("Writing to: %s\n", output_filename);

  /* Open output file */
  FILE *fp = fopen(output_filename, "wb");
  if (!fp) {
    fprintf(stderr, "Error: Cannot create output file '%s'\n", output_filename);
    return 1;
  }

  /* Write the tar data */
  size_t written = fwrite(binary_tar_data, 1, binary_tar_size, fp);
  fclose(fp);

  if (written != binary_tar_size) {
    fprintf(stderr, "Error: Failed to write complete tar data\n");
    fprintf(stderr, "Expected %zu bytes, wrote %zu bytes\n", binary_tar_size,
            written);
    return 1;
  }

  printf("\n✓ Success! Wrote %zu bytes to %s\n\n", written, output_filename);
  printf("To inspect the tar file:\n");
  printf("  tar -tvf %s              # List contents\n", output_filename);
  printf("  tar -xvf %s              # Extract all files\n", output_filename);
  printf("  tar -xvf %s test.lua     # Extract specific file\n",
         output_filename);

  return 0;
}
