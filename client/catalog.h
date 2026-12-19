#ifndef CATALOG_H
#define CATALOG_H
#define MAX_APPS 512
#define MAX_XML (1024 * 1024)
#define MAX_FILENAME 100
typedef struct {
    char name[128], version[40], year[16], category[96], description[512], filename[MAX_FILENAME+1];
    int available;
} App;
typedef struct { int n; App apps[MAX_APPS]; } Catalog;
int mall_filename(const char *);
int mall_parse(const char *, Catalog *);
#endif
