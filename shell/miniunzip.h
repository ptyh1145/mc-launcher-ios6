/* miniunzip.h - zip extraction used for in-app data pack import. */
#pragma once
#include <stddef.h>

/* Extracts zip_path into dest_dir (dest_dir must already exist).
 * 0 = all entries written; >0 = number of failed entries; <0 = fatal, see err. */
int miniunzip_extract(const char *zip_path, const char *dest_dir, char *err, size_t errlen);
