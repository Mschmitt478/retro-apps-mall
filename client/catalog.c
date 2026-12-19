#include "catalog.h"
#include <string.h>
static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c; }
static int equal(const char *a, const char *b) {
    while (*a && lower(*a) == lower(*b)) { ++a; ++b; }
    return lower(*a) == lower(*b);
}
static int alnum_ascii(int c) {
    return (c >= '0' && c <= '9') || (lower(c) >= 'a' && lower(c) <= 'z');
}
int mall_filename(const char *name) {
    const char *p, *ext = strrchr(name, '.'), *dot = strchr(name, '.');
    size_t n = strlen(name);
    char head[5] = {0};
    if (!n || n > MAX_FILENAME || !alnum_ascii(name[0]) || !ext || !dot)
        return 0;
    if (!equal(ext,".exe") && !equal(ext,".msi") && !equal(ext,".zip") && !equal(ext,".7z"))
        return 0;
    for (p = name; *p; ++p)
        if (!alnum_ascii(*p) && *p != '.' && *p != '-' && *p != '_') return 0;
    if ((size_t)(dot - name) < sizeof(head)) {
        memcpy(head,name,(size_t)(dot-name));
        if (equal(head,"con") || equal(head,"prn") || equal(head,"aux") || equal(head,"nul"))
            return 0;
        if (strlen(head)==4 && head[3]>='0' && head[3]<='9') {
            head[3]=0;
            if (equal(head,"com") || equal(head,"lpt")) return 0;
        }
    }
    return 1;
}
static int field(const char *begin, const char *end, const char *key, char *out, size_t cap) {
    char tag[32];
    const char *a, *b;
    size_t o=0, k=strlen(key);
    tag[0]='<'; memcpy(tag+1,key,k); tag[k+1]='>'; tag[k+2]=0;
    a=strstr(begin,tag);
    if (!a || a>=end) return 0;
    a+=k+2;
    tag[1]='/'; memcpy(tag+2,key,k); tag[k+2]='>'; tag[k+3]=0;
    b=strstr(a,tag);
    if (!b || b>end) return 0;
    for (; a<b; ++a) {
        char c=*a;
        if (c=='<') return 0;
        if (c=='&') {
            if (b-a>=5 && !memcmp(a,"&amp;",5)) { c='&'; a+=4; }
            else if (b-a>=4 && !memcmp(a,"&lt;",4)) { c='<'; a+=3; }
            else if (b-a>=4 && !memcmp(a,"&gt;",4)) { c='>'; a+=3; }
            else if (b-a>=6 && !memcmp(a,"&quot;",6)) { c='"'; a+=5; }
            else if (b-a>=6 && !memcmp(a,"&apos;",6)) { c=39; a+=5; }
            else return 0;
        }
        if (o+1>=cap) return 0;
        out[o++]=c;
    }
    out[o]=0;
    return o>0;
}
static const char *spaces(const char *p) {
    while (*p==' ' || *p=='\r' || *p=='\n' || *p=='\t') ++p;
    return p;
}
int mall_parse(const char *xml, Catalog *out) {
    static const char header[]="<catalog version=\"1\">";
    static const char item[]="<app available=\"";
    const char *p=spaces(xml), *q;
    out->n=0;
    if (!strncmp(p,"<?xml ",6)) {
        q=strstr(p,"?>");
        if (!q) return 0;
        p=spaces(q+2);
    }
    if (strncmp(p,header,sizeof(header)-1)) return 0;
    p=spaces(p+sizeof(header)-1);
    while (strncmp(p,"</catalog>",10)) {
        App *a;
        int i;
        if (out->n==MAX_APPS || strncmp(p,item,sizeof(item)-1)) return 0;
        p+=sizeof(item)-1;
        if ((*p!='1' && *p!='0') || p[1]!='"' || p[2]!='>') return 0;
        a=&out->apps[out->n];
        a->available=(*p=='1');
        p+=3;
        q=strstr(p,"</app>");
        if (!q) return 0;
#define GET(key) if (!field(p,q,#key,a->key,sizeof(a->key))) return 0
        GET(name); GET(version); GET(year); GET(category); GET(description); GET(filename);
#undef GET
        if (!mall_filename(a->filename)) return 0;
        for (i=0;i<out->n;++i) if (equal(a->filename,out->apps[i].filename)) return 0;
        ++out->n;
        p=spaces(q+6);
    }
    return *spaces(p+10)==0;
}
