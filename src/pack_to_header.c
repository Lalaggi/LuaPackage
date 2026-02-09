/*
 * pack_to_header.c
 *
 * Recursively processes all files in ./include/ directory:
 * - Compiles .lua files to Lua bytecode in memory
 * - Reads all other files as raw binary data
 * - Packages everything into a tar archive (using a temporary file, then loaded
 * to memory)
 * - Generates binary.h with the tar archive data
 *
 * Compilation:
 *   gcc -o pack_to_header pack_to_header.c -ltar -llua -lm -ldl
 *
 * Usage:
 *   ./pack_to_header
 */

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <lauxlib.h>
#include <libtar.h>
#include <lua.h>
#include <lualib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <zlib.h>

#define INPUT_DIR "include"
#define OUTPUT_HEADER "binary.h"
#define MAX_PATH 4096

/* Structure to hold in-memory tar archive */
typedef struct {
  unsigned char *data;
  size_t size;
  size_t capacity;
  size_t position; /* for reading */
} MemoryBuffer;

/* Structure to hold file data in memory */
typedef struct {
  char *path;          /* relative path */
  unsigned char *data; /* file contents */
  size_t size;         /* size of data */
} FileEntry;

/* Dynamic array of file entries */
typedef struct {
  FileEntry *entries;
  size_t count;
  size_t capacity;
} FileList;

/* ========================================================================
 * Memory Buffer Functions (for in-memory tar operations)
 * ======================================================================== */

MemoryBuffer *memory_buffer_create(size_t initial_capacity) {
  MemoryBuffer *buf = malloc(sizeof(MemoryBuffer));
  if (!buf)
    return NULL;

  buf->data = malloc(initial_capacity);
  if (!buf->data) {
    free(buf);
    return NULL;
  }

  buf->size = 0;
  buf->capacity = initial_capacity;
  buf->position = 0;
  return buf;
}

void memory_buffer_destroy(MemoryBuffer *buf) {
  if (buf) {
    free(buf->data);
    free(buf);
  }
}

int memory_buffer_ensure_capacity(MemoryBuffer *buf, size_t needed) {
  if (buf->size + needed <= buf->capacity) {
    return 0;
  }

  size_t new_capacity = buf->capacity * 2;
  while (new_capacity < buf->size + needed) {
    new_capacity *= 2;
  }

  unsigned char *new_data = realloc(buf->data, new_capacity);
  if (!new_data) {
    return -1;
  }

  buf->data = new_data;
  buf->capacity = new_capacity;
  return 0;
}

/* ========================================================================
 * File List Management
 * ======================================================================== */

FileList *file_list_create(void) {
  FileList *list = malloc(sizeof(FileList));
  if (!list)
    return NULL;

  list->capacity = 16;
  list->entries = malloc(sizeof(FileEntry) * list->capacity);
  if (!list->entries) {
    free(list);
    return NULL;
  }

  list->count = 0;
  return list;
}

void file_list_destroy(FileList *list) {
  if (!list)
    return;

  for (size_t i = 0; i < list->count; i++) {
    free(list->entries[i].path);
    free(list->entries[i].data);
  }
  free(list->entries);
  free(list);
}

int file_list_add(FileList *list, const char *path, unsigned char *data,
                  size_t size) {
  if (list->count >= list->capacity) {
    size_t new_capacity = list->capacity * 2;
    FileEntry *new_entries =
        realloc(list->entries, sizeof(FileEntry) * new_capacity);
    if (!new_entries) {
      return -1;
    }
    list->entries = new_entries;
    list->capacity = new_capacity;
  }

  FileEntry *entry = &list->entries[list->count];
  entry->path = strdup(path);
  if (!entry->path) {
    return -1;
  }

  entry->data = data;
  entry->size = size;
  list->count++;

  return 0;
}

/* ========================================================================
 * Lua Bytecode Compilation
 * ======================================================================== */

/* Writer function for lua_dump */
static int lua_writer(lua_State *L, const void *p, size_t sz, void *ud) {
  (void)L; /* unused */
  MemoryBuffer *buf = (MemoryBuffer *)ud;

  if (memory_buffer_ensure_capacity(buf, sz) != 0) {
    return 1; /* error */
  }

  memcpy(buf->data + buf->size, p, sz);
  buf->size += sz;
  return 0; /* success */
}

/* Compile Lua file to bytecode in memory */
unsigned char *compile_lua_file(const char *filepath, size_t *out_size) {
  lua_State *L = luaL_newstate();
  if (!L) {
    fprintf(stderr, "Error: Failed to create Lua state\n");
    return NULL;
  }

  /* Load the Lua file */
  if (luaL_loadfile(L, filepath) != LUA_OK) {
    fprintf(stderr, "Error compiling %s: %s\n", filepath, lua_tostring(L, -1));
    lua_close(L);
    return NULL;
  }

  /* Dump to memory buffer */
  MemoryBuffer *buf = memory_buffer_create(4096);
  if (!buf) {
    fprintf(stderr, "Error: Failed to allocate memory buffer\n");
    lua_close(L);
    return NULL;
  }

  if (lua_dump(L, lua_writer, buf, 0) != 0) {
    fprintf(stderr, "Error: lua_dump failed for %s\n", filepath);
    memory_buffer_destroy(buf);
    lua_close(L);
    return NULL;
  }

  lua_close(L);

  *out_size = buf->size;
  unsigned char *result = buf->data;
  free(buf); /* free the structure but not the data */

  return result;
}

/* ========================================================================
 * File Processing
 * ======================================================================== */

/* Check if filename ends with .lua */
int is_lua_file(const char *filename) {
  size_t len = strlen(filename);
  return (len > 4 && strcmp(filename + len - 4, ".lua") == 0);
}

/* Read a file into memory */
unsigned char *read_file_to_memory(const char *filepath, size_t *out_size) {
  FILE *fp = fopen(filepath, "rb");
  if (!fp) {
    fprintf(stderr, "Error: Cannot open file %s: %s\n", filepath,
            strerror(errno));
    return NULL;
  }

  /* Get file size */
  fseek(fp, 0, SEEK_END);
  long file_size = ftell(fp);
  fseek(fp, 0, SEEK_SET);

  if (file_size < 0) {
    fprintf(stderr, "Error: Cannot determine size of %s\n", filepath);
    fclose(fp);
    return NULL;
  }

  /* Allocate buffer */
  unsigned char *data = malloc(file_size);
  if (!data) {
    fprintf(stderr, "Error: Cannot allocate memory for %s\n", filepath);
    fclose(fp);
    return NULL;
  }

  /* Read file */
  size_t read_size = fread(data, 1, file_size, fp);
  fclose(fp);

  if (read_size != (size_t)file_size) {
    fprintf(stderr, "Error: Failed to read complete file %s\n", filepath);
    free(data);
    return NULL;
  }

  *out_size = file_size;
  return data;
}

/* Recursively process directory */
int process_directory(const char *dirpath, const char *base_path,
                      FileList *file_list) {
  DIR *dir = opendir(dirpath);
  if (!dir) {
    fprintf(stderr, "Error: Cannot open directory %s: %s\n", dirpath,
            strerror(errno));
    return -1;
  }

  struct dirent *entry;
  while ((entry = readdir(dir)) != NULL) {
    /* Skip . and .. */
    if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
      continue;
    }

    /* Build full path */
    char fullpath[MAX_PATH];
    snprintf(fullpath, sizeof(fullpath), "%s/%s", dirpath, entry->d_name);

    /* Build relative path (relative to base_path) */
    char relpath[MAX_PATH];
    const char *rel_start = fullpath + strlen(base_path);
    if (*rel_start == '/')
      rel_start++;
    snprintf(relpath, sizeof(relpath), "%s", rel_start);

    struct stat st;
    if (stat(fullpath, &st) != 0) {
      fprintf(stderr, "Warning: Cannot stat %s: %s\n", fullpath,
              strerror(errno));
      continue;
    }

    if (S_ISDIR(st.st_mode)) {
      /* Recursively process subdirectory */
      if (process_directory(fullpath, base_path, file_list) != 0) {
        closedir(dir);
        return -1;
      }
    } else if (S_ISREG(st.st_mode)) {
      unsigned char *data;
      size_t size;

      /* Process based on file type */
      if (is_lua_file(entry->d_name)) {
        printf("Compiling Lua: %s\n", relpath);
        data = compile_lua_file(fullpath, &size);
        if (!data) {
          closedir(dir);
          return -1;
        }
      } else {
        printf("Reading file: %s\n", relpath);
        data = read_file_to_memory(fullpath, &size);
        if (!data) {
          closedir(dir);
          return -1;
        }
      }

      /* Add to file list */
      if (file_list_add(file_list, relpath, data, size) != 0) {
        fprintf(stderr, "Error: Failed to add file to list\n");
        free(data);
        closedir(dir);
        return -1;
      }
    }
  }

  closedir(dir);
  return 0;
}

/* ========================================================================
 * TAR Archive Creation (In-Memory)
 * ======================================================================== */

MemoryBuffer *create_tar_archive(FileList *file_list) {
  /* Create a temporary tar file */
  char temp_tar[MAX_PATH];
  snprintf(temp_tar, sizeof(temp_tar), "/tmp/pack_archive_%d.tar", getpid());

  /* Create tar archive using libtar with a real file */
  TAR *tar;
  if (tar_open(&tar, temp_tar, NULL, O_WRONLY | O_CREAT | O_TRUNC, 0644,
               TAR_GNU) != 0) {
    fprintf(stderr, "Error: Failed to create tar file\n");
    return NULL;
  }

  /* Add each file to tar archive */
  for (size_t i = 0; i < file_list->count; i++) {
    FileEntry *entry = &file_list->entries[i];

    printf("Adding to tar: %s (%zu bytes)\n", entry->path, entry->size);

    /* Create a temporary file with the actual content */
    char temp_path[MAX_PATH];
    snprintf(temp_path, sizeof(temp_path), "/tmp/pack_temp_%d_%zu", getpid(),
             i);

    FILE *temp_fp = fopen(temp_path, "wb");
    if (!temp_fp) {
      fprintf(stderr, "Error: Cannot create temp file\n");
      tar_close(tar);
      unlink(temp_tar);
      return NULL;
    }

    fwrite(entry->data, 1, entry->size, temp_fp);
    fclose(temp_fp);

    /* Add to tar */
    if (tar_append_file(tar, temp_path, entry->path) != 0) {
      fprintf(stderr, "Error: Failed to add %s to tar archive\n", entry->path);
      unlink(temp_path);
      tar_close(tar);
      unlink(temp_tar);
      return NULL;
    }

    unlink(temp_path);
  }

  /* Finalize tar archive */
  if (tar_append_eof(tar) != 0) {
    fprintf(stderr, "Error: Failed to finalize tar archive\n");
    tar_close(tar);
    unlink(temp_tar);
    return NULL;
  }

  tar_close(tar);

  /* Now read the tar file into memory */
  FILE *fp = fopen(temp_tar, "rb");
  if (!fp) {
    fprintf(stderr, "Error: Cannot open tar file for reading\n");
    unlink(temp_tar);
    return NULL;
  }

  /* Get file size */
  fseek(fp, 0, SEEK_END);
  long tar_size = ftell(fp);
  fseek(fp, 0, SEEK_SET);

  if (tar_size < 0) {
    fprintf(stderr, "Error: Cannot determine tar file size\n");
    fclose(fp);
    unlink(temp_tar);
    return NULL;
  }

  /* Create memory buffer and read tar into it */
  MemoryBuffer *tar_buffer = memory_buffer_create(tar_size);
  if (!tar_buffer) {
    fprintf(stderr, "Error: Failed to create tar buffer\n");
    fclose(fp);
    unlink(temp_tar);
    return NULL;
  }

  size_t bytes_read = fread(tar_buffer->data, 1, tar_size, fp);
  fclose(fp);
  unlink(temp_tar);

  if (bytes_read != (size_t)tar_size) {
    fprintf(stderr, "Error: Failed to read complete tar file\n");
    memory_buffer_destroy(tar_buffer);
    return NULL;
  }

  tar_buffer->size = tar_size;

  printf("\nTar archive created: %zu bytes\n", tar_buffer->size);
  return tar_buffer;
}

/* ========================================================================
 * Header File Generation
 * ======================================================================== */

int generate_header_file(const char *output_path, MemoryBuffer *tar_buffer) {
  FILE *fp = fopen(output_path, "w");
  if (!fp) {
    fprintf(stderr, "Error: Cannot create output file %s: %s\n", output_path,
            strerror(errno));
    return -1;
  }

  fprintf(fp, "/* Auto-generated binary data header */\n");
  fprintf(fp, "/* Generated from files in %s directory */\n\n", INPUT_DIR);
  fprintf(fp, "#ifndef BINARY_H\n");
  fprintf(fp, "#define BINARY_H\n\n");
  fprintf(fp, "#include <stddef.h>\n\n");

  fprintf(fp, "/* TAR archive containing all processed files */\n");
  fprintf(fp, "static const unsigned char binary_tar_data[] = {\n");

  /* Write binary data as hex bytes */
  for (size_t i = 0; i < tar_buffer->size; i++) {
    if (i % 12 == 0) {
      fprintf(fp, "    ");
    }
    fprintf(fp, "0x%02x", tar_buffer->data[i]);
    if (i < tar_buffer->size - 1) {
      fprintf(fp, ",");
    }
    if (i % 12 == 11 || i == tar_buffer->size - 1) {
      fprintf(fp, "\n");
    } else {
      fprintf(fp, " ");
    }
  }

  fprintf(fp, "};\n\n");
  fprintf(fp, "static const size_t binary_tar_size = %zu;\n\n",
          tar_buffer->size);
  fprintf(fp, "#endif /* BINARY_H */\n");

  fclose(fp);

  printf("\nHeader file generated: %s\n", output_path);
  printf("Array size: %zu bytes\n", tar_buffer->size);

  return 0;
}
unsigned char *gzip_compress(const unsigned char *input, size_t input_size,
                             size_t *out_size) {
  char tmp_path[] = "/tmp/pack_gzip_XXXXXX";
  int fd = mkstemp(tmp_path);
  if (fd < 0) {
    perror("mkstemp");
    return NULL;
  }
  close(fd);

  gzFile gz = gzopen(tmp_path, "wb9");
  if (!gz) {
    unlink(tmp_path);
    return NULL;
  }

  if (gzwrite(gz, input, input_size) != (int)input_size) {
    gzclose(gz);
    unlink(tmp_path);
    return NULL;
  }

  gzclose(gz);

  /* Read gzip file back into memory */
  FILE *fp = fopen(tmp_path, "rb");
  fseek(fp, 0, SEEK_END);
  long size = ftell(fp);
  fseek(fp, 0, SEEK_SET);

  unsigned char *out = malloc(size);
  fread(out, 1, size, fp);
  fclose(fp);
  unlink(tmp_path);

  *out_size = size;
  return out;
}

/* ========================================================================
 * Main
 * ======================================================================== */

int main(void) {
  printf("Starting file processing...\n\n");

  /* Check if input directory exists */
  struct stat st;
  if (stat(INPUT_DIR, &st) != 0 || !S_ISDIR(st.st_mode)) {
    fprintf(stderr,
            "Error: Directory '%s' does not exist or is not a directory\n",
            INPUT_DIR);
    return 1;
  }

  /* Create file list */
  FileList *file_list = file_list_create();
  if (!file_list) {
    fprintf(stderr, "Error: Failed to create file list\n");
    return 1;
  }

  /* Process all files recursively */
  if (process_directory(INPUT_DIR, INPUT_DIR, file_list) != 0) {
    file_list_destroy(file_list);
    return 1;
  }

  printf("\nProcessed %zu files\n\n", file_list->count);

  if (file_list->count == 0) {
    printf("Warning: No files found in %s directory\n", INPUT_DIR);
    file_list_destroy(file_list);
    return 0;
  }

  /* Create in-memory tar archive */
  printf("Creating tar archive in memory...\n");
  MemoryBuffer *tar_buffer = create_tar_archive(file_list);
  if (!tar_buffer) {
    file_list_destroy(file_list);
    return 1;
  }
  /* Compress tar archive */
  printf("Compressing tar archive with gzip...\n");
  size_t gz_size = 0;
  unsigned char *gz_data =
      gzip_compress(tar_buffer->data, tar_buffer->size, &gz_size);
  if (!gz_data) {
    memory_buffer_destroy(tar_buffer);
    file_list_destroy(file_list);
    return 1;
  }

  /* Wrap gzip data in a MemoryBuffer for header generation */
  MemoryBuffer gz_buf = {
      .data = gz_data, .size = gz_size, .capacity = gz_size, .position = 0};

  /* Generate header file */
  if (generate_header_file(OUTPUT_HEADER, &gz_buf) != 0) {
    memory_buffer_destroy(tar_buffer);
    file_list_destroy(file_list);
    return 1;
  }

  /* Cleanup */
  memory_buffer_destroy(tar_buffer);
  file_list_destroy(file_list);
  free(gz_data);
  printf("\nSuccess! Binary data packaged into %s\n", OUTPUT_HEADER);
  return 0;
}
