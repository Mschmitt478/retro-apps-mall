#include "catalog.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>
static char wire[MAX_XML+1];
static Catalog out;
int main(void) {
    size_t n=fread(wire,1,MAX_XML,stdin);
    assert(!ferror(stdin)&&n<MAX_XML);
    wire[n]=0;
    assert(mall_parse(wire,&out));
    assert(out.n==2);
    assert(!strcmp(out.apps[0].name,"7-Zip"));
    assert(!strcmp(out.apps[0].version,"4.65"));
    assert(!strcmp(out.apps[0].filename,"7z465.exe"));
    assert(out.apps[0].available);
    assert(!strcmp(out.apps[1].category,"Games & emulation"));
    assert(out.apps[1].available);
    assert(mall_parse("<catalog version=\"1\"></catalog>",&out)&&out.n==0);
    assert(!mall_parse("<catalog version=\"2\"></catalog>",&out));
    assert(!mall_parse("<catalog version=\"1\"><app available=\"1\"></app></catalog>",&out));
    assert(!mall_parse("<catalog version=\"1\">", &out));
    assert(mall_filename("safe-name.7z"));
    assert(!mall_filename("dir/file.exe") && !mall_filename("aux.exe") && !mall_filename("com1.zip"));
    assert(!mall_filename("file.exe ") && !mall_filename("file.txt") && !mall_filename("a.exe:stream"));
    puts("PASS: compiled C parser accepted the live mall catalog and rejected unsupported input.");
}
