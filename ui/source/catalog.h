#pragma once
#include "../assets/build_lookup.h"
typedef struct {uint64_t id; const char *name; bool edition;} Listing;
static const Listing titles[]={
#include "../assets/combined.inc"
};
enum { TITLE_COUNT=sizeof titles/sizeof titles[0] };
static bool catalog,by_id;
static int cursor,first_title;
static const Listing *sorted[TITLE_COUNT];
static const Listing *lookup(uint64_t id){
    int lo=0,hi=TITLE_COUNT;
    while(lo<hi){
        int mid=(lo+hi)/2;
        if(titles[mid].id<id)lo=mid+1;else hi=mid;
    }
    return lo<TITLE_COUNT&&titles[lo].id==id?&titles[lo]:NULL;
}
static const char *known_title(uint64_t id){
    const Listing *p=lookup(id);
    if(!p&&catalog_nx_base(id))p=lookup(catalog_nx_base(id));
    if(!p||!strcmp(p->name,"Name unavailable")||!strcmp(p->name,"Multiple titles listed"))return NULL;
    return p->name;
}
static int alphabetic(const void *a,const void *b){
    const Listing *x=*(const Listing *const*)a,*y=*(const Listing *const*)b;
    int result=strcasecmp(x->name,y->name);
    return result?result:(x->id>y->id)-(x->id<y->id);
}
static void arrange(uint64_t target){
    for(int i=0;i<TITLE_COUNT;i++)sorted[i]=titles+i;
    if(!by_id)qsort(sorted,TITLE_COUNT,sizeof sorted[0],alphabetic);
    if(!lookup(target)&&catalog_nx_base(target))target=catalog_nx_base(target);
    first_title=cursor=0;
    for(int i=0;i<TITLE_COUNT;i++)if(sorted[i]->id==target)cursor=i;
}
