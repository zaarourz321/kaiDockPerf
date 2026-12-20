#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include "../assets/stb_truetype.h"
extern const unsigned char dock_font[];
__asm__(".pushsection .rodata\n.balign 8\n.global dock_font\ndock_font:\n.incbin \"assets/NotoSans-Regular.ttf\"\n.popsection");
typedef uint32_t Ink;
static stbtt_fontinfo face;
static Ink *canvas;
static int pitch;
#define BG 0x0b121c
#define PANEL 0x142130
#define LINE 0x253748
#define DIM 0x9fb3c7
#define WHITE 0xf3f8ff
#define MINT 0x65f3c6
#define GOLD 0xffbc71
#define RED 0xff887e
static Ink mix(Ink a,Ink b,int t){
    unsigned s=256-t;
    return ((((a&0xff00ff)*s+(b&0xff00ff)*t)>>8)&0xff00ff) |
           ((((a&0xff00)*s+(b&0xff00)*t)>>8)&0xff00);
}
static Ink rgba(Ink c){return 0xff000000u|((c&255)<<16)|(c&0xff00)|((c>>16)&255);}
static void box(int x,int y,int w,int h,int radius,Ink c){
    Ink fill=rgba(c);
    for(int i=0;i<h;i++){
        if(y+i<0||y+i>=720) continue;
        int dy=radius-(i<h-1-i?i:h-1-i);
        int edge=dy>0?radius-(int)sqrtf(radius*radius-dy*dy):0;
        int a=x+edge,b=x+w-edge;
        for(int j=a<0?0:a;j<b&&j<1280;j++) canvas[(y+i)*pitch+j]=fill;
    }
}
static void stroke(int x,int y,int x1,int y1,int r,Ink c){
    int n=abs(x1-x)+abs(y1-y)+1;
    for(int i=0;i<=n;i++) box(x+(x1-x)*i/n-r,y+(y1-y)*i/n-r,2*r+1,2*r+1,r,c);
}
static unsigned codepoint(const unsigned char **p){
    unsigned c=*(*p)++;
    if(c<128) return c;
    int n=c>=240?3:c>=224?2:1;
    if(c<194||c>244) return '?';
    c&=127>>(n+1);
    while(n--){if((**p&192)!=128)return '?'; c=c*64+(*(*p)++&63);}
    return c;
}
// Baseline coordinates. All text is clipped to its column, including UTF-8 game names.
static void label(int x,int y,int width,int size,Ink color,const char *fmt,...) __attribute__((format(printf,6,7)));
static void label(int x,int y,int width,int size,Ink color,const char *fmt,...){
    char str[640]; va_list ap; va_start(ap,fmt); vsnprintf(str,sizeof str,fmt,ap); va_end(ap);
    const unsigned char *p=(const unsigned char*)str;
    float scale=stbtt_ScaleForMappingEmToPixels(&face,size), pen=x;
    Ink paint=rgba(color);
    while(*p && pen<x+width){
        int cp=codepoint(&p),advance,lsb,l,t,r,b;
        stbtt_GetCodepointHMetrics(&face,cp,&advance,&lsb);
        stbtt_GetCodepointBitmapBox(&face,cp,scale,scale,&l,&t,&r,&b);
        int w=r-l,h=b-t;
        unsigned char mask[96*96];
        if(w>0&&h>0&&w<=96&&h<=96){
            stbtt_MakeCodepointBitmap(&face,mask,w,h,w,scale,scale,cp);
            for(int j=0;j<h;j++)for(int i=0;i<w;i++){
                int px=(int)(pen+.5f)+l+i,py=y+t+j;
                if(px>=x+width||px<0||px>=1280||py<0||py>=720) continue;
                int a=mask[j*w+i];
                if(size>=24&&i&&mask[j*w+i-1]>a)a=mask[j*w+i-1];
                Ink *dst=canvas+py*pitch+px;
                if(a)*dst=0xff000000|mix(*dst,paint,a+1);
            }
        }
        pen+=advance*scale;
    }
}
static void icon(int i,int x,int y,Ink c){
    if(i==0){
        const int d[]={0,0,6,0,10,-9,15,9,19,0,26,0};
        for(int k=0;k<10;k+=2)stroke(x+d[k],y+d[k+1],x+d[k+2],y+d[k+3],1,c);
    }else if(i==1){
        for(int k=0;k<4;k++)box(x+2+k%2*13,y-10+k/2*13,9,9,2,c);
    }else if(i==2){
        for(int k=0;k<3;k++){
            box(x,y-9+k*8,25,2,0,c); box(x+(k==1?14:4),y-11+k*8,6,6,2,c);
        }
    }else if(i==3){
        for(int k=0;k<3;k++){
            stroke(x+2,y-5+k*6,x+13,y+k*6,1,c);stroke(x+13,y+k*6,x+24,y-5+k*6,1,c);
        }
        stroke(x+2,y-5,x+13,y-10,1,c);stroke(x+13,y-10,x+24,y-5,1,c);
    }else{
        stroke(x+2,y-8,x+10,y,1,c);stroke(x+10,y,x+2,y+8,1,c);box(x+14,y+6,12,3,0,c);
    }
}
static void landscape(void){
    // Layered ridgelines and a striped sunset, generated at display resolution.
    for(int x=0;x<910;x++){
        int fade=x<320?0:x>720?256:(x-320)*256/400;
        int dx=x-724;
        for(int y=0;y<236;y++){
            if((x<16||x>=894)&&(y<16||y>=220)){
                int a=x<16?16-x:x-893,b=y<16?16-y:y-219;
                if(a*a+b*b>256)continue;
            }
            Ink sky=mix(0x143d50,0x80e1c7,y);
            if(dx*dx+(y-99)*(y-99)<62*62&&(y<92||y%8>1))sky=mix(0xffedac,0xff825a,y);
            canvas[(120+y)*pitch+x+330]=rgba(mix(0x152d38,sky,fade));
        }
        if(!fade)continue;
        for(int k=0;k<6;k++){
            int top=134+k*19+27*sin(x*.016+k*.72)+9*sin(x*.039+k)+2*sin(x*.15);
            static const Ink colors[]={0x459e9a,0x297e80,0x206471,0x18485b,0x123848,0x102837};
            for(int y=top;y<236;y++){
                if(x>=894&&y>=220&&(x-893)*(x-893)+(y-219)*(y-219)>256)continue;
                canvas[(120+y)*pitch+x+330]=rgba(mix(0x152d38,y==top?mix(colors[k],MINT,55):colors[k],fade));
            }
        }
    }
}
