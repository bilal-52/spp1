#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define MAX_FILES 32
#define MAX_SIZE (200 * 1024 * 1024) // 200 MB

int is_ascii_text_file(const char *filename) {
    FILE *fp = fopen(filename, "rb");
    if (!fp) return 0;
    int ch;
    while ((ch = fgetc(fp)) != EOF) {
        if (ch < 0 || ch > 127) {
            fclose(fp);
            return 0; 
        }
    }
    fclose(fp);
    return 1; 
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Kullanım: tarsau -b dosya1 ... -o arsiv.sau VEYA tarsau -a arsiv.sau dizin\n");
        return 1;
    }

    if (strcmp(argv[1], "-b") == 0) {
        char *files[MAX_FILES + 1];
        int file_count = 0;
        char *output_file = "a.sau"; 

        for (int i = 2; i < argc; i++) {
            if (strcmp(argv[i], "-o") == 0) {
                if (i + 1 < argc) {
                    output_file = argv[i + 1];
                    i++; 
                } else {
                    printf("Hata: -o parametresinden sonra dosya adi belirtilmedi.\n");
                    return 1;
                }
            } else {
                if (file_count < MAX_FILES) {
                    files[file_count++] = argv[i];
                } else {
                    printf("Hata: Giris dosyasi sayisi en fazla 32 olabilir.\n");
                    return 1;
                }
            }
        }

        if (file_count == 0) {
            printf("Hata: Arsivlenecek dosya belirtilmedi.\n");
            return 1;
        }

        long total_size = 0;
        struct stat st;

        for (int i = 0; i < file_count; i++) {
            if (stat(files[i], &st) != 0 || !S_ISREG(st.st_mode) || !is_ascii_text_file(files[i])) {
                printf("%s giriş dosyasının formatı uyumsuzdur!\n", files[i]);
                return 0; 
            }
            total_size += st.st_size;
        }

        if (total_size > MAX_SIZE) {
            printf("Hata: Giris dosyalarinin toplam boyutu 200 MB'i gecemez.\n");
            return 1;
        }

        FILE *out_fp = fopen(output_file, "w");
        if (!out_fp) {
            printf("Hata: %s dosyasi olusturulamadi.\n", output_file);
            return 1;
        }

        char header_content[8192] = "";
        char temp_record[256];

        for (int i = 0; i < file_count; i++) {
            stat(files[i], &st);
            mode_t perms = st.st_mode & (S_IRWXU | S_IRWXG | S_IRWXO); 
            sprintf(temp_record, "|%s,%o,%ld|", files[i], perms, st.st_size);
            strcat(header_content, temp_record);
        }

        int header_length = strlen(header_content);
        char header_size_str[11];
        sprintf(header_size_str, "%010d", header_length); 

        fwrite(header_size_str, 1, 10, out_fp);
        fwrite(header_content, 1, header_length, out_fp);

        for (int i = 0; i < file_count; i++) {
            FILE *in_fp = fopen(files[i], "r");
            if (in_fp) {
                char buffer[1024];
                size_t bytes_read;
                while ((bytes_read = fread(buffer, 1, sizeof(buffer), in_fp)) > 0) {
                    fwrite(buffer, 1, bytes_read, out_fp);
                }
                fclose(in_fp);
            }
        }

        fclose(out_fp);
        printf("Dosyalar birleştirildi.\n"); 

    } 
    else if (strcmp(argv[1], "-a") == 0) {
        if (argc < 3 || argc > 4) {
            printf("Hata: -a kullanimi hatali.\n");
            return 1;
        }

        char *archive_file = argv[2];
        char *target_dir = "."; 

        if (argc == 4) {
            target_dir = argv[3];
        }

        FILE *in_fp = fopen(archive_file, "r");
        if (!in_fp) {
            printf("Arşiv dosyası uygunsuz veya bozuk!\n");
            return 0;
        }

        char header_size_str[11] = {0};
        if (fread(header_size_str, 1, 10, in_fp) != 10) {
            printf("Arşiv dosyası uygunsuz veya bozuk!\n");
            fclose(in_fp);
            return 0;
        }

        int header_length = atoi(header_size_str);
        if (header_length <= 0 || header_length > 8192) {
            printf("Arşiv dosyası uygunsuz veya bozuk!\n");
            fclose(in_fp);
            return 0;
        }

        char *header_content = malloc(header_length + 1);
        fread(header_content, 1, header_length, in_fp);
        header_content[header_length] = '\0';

        if (strcmp(target_dir, ".") != 0) {
            struct stat st = {0};
            if (stat(target_dir, &st) == -1) {
                mkdir(target_dir, 0755); 
            }
        }

        char *record = strtok(header_content, "|");
        char extracted_files[1024] = "";

        while (record != NULL) {
            char filename[256];
            int perms;
            long size;

            if (sscanf(record, "%[^,],%o,%ld", filename, &perms, &size) == 3) {
                char filepath[512];
                if (strcmp(target_dir, ".") == 0) {
                    sprintf(filepath, "%s", filename);
                } else {
                    sprintf(filepath, "%s/%s", target_dir, filename);
                }

                FILE *out_fp = fopen(filepath, "w");
                if (out_fp) {
                    char *file_data = malloc(size);
                    fread(file_data, 1, size, in_fp);
                    fwrite(file_data, 1, size, out_fp);
                    fclose(out_fp);
                    free(file_data);

                    chmod(filepath, perms);

                    if (strlen(extracted_files) > 0) {
                        strcat(extracted_files, ", ");
                    }
                    strcat(extracted_files, filename);
                }
            }
            record = strtok(NULL, "|");
        }

        if (strcmp(target_dir, ".") == 0) {
            printf("Gecerli dizinde %s dosyalari acildi.\n", extracted_files);
        } else {
            printf("%s dizininde %s dosyalari acildi.\n", target_dir, extracted_files);
        }

        free(header_content);
        fclose(in_fp);
    } else {
        printf("Gecersiz parametre.\n");
    }

    return 0;
}