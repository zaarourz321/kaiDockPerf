#pragma once
#include <tesla.hpp>
#include <cmath>
namespace skin {
using C=tsl::Color;
using R=tsl::gfx::Renderer;
constexpr C navy{1,2,3,15},mint{6,15,12,15},peach{15,11,7,15},ice{9,12,15,15},
            pale{14,15,15,15},dim{10,11,12,15},dark{0,1,2,15};
inline void hero(R *r,int x,int y,int w,const std::string& name,const std::string& state){
    r->drawRoundedRect(x,y+3,w,92,12,C{1,3,4,15});
    r->drawCircle(x+w-58,y+36,22,true,peach);
    for(int i=0;i<4;i++)r->drawRect(x+w-81,y+39+i*5,46,1,C{1,3,4,15});
    constexpr C ridges[]={{4,10,10,15},{2,7,8,15},{1,5,6,15},{1,3,4,15}};
    for(int j=0;j<4;j++)for(int i=0;i<151;i++){
        int h=static_cast<int>((43-8*j+10*std::sin(.064*i+.9*j)+4*std::sin(.17*i+j))*std::min(i,44)/44);
        r->drawRect(x+w-155+i,y+88-h,1,h+1,ridges[j]);
    }
    for(int j=0;j<3;j++)for(int i=0;i<18;i++)
        r->drawRect(x+16+j*9+(17-i)/3,y+17+i,6,1,j==2?peach:mint);
    r->drawString("DOCKPERF",false,x+55,y+33,16,mint,w-145);
    r->drawString(name,false,x+16,y+59,18,pale,w-112);
    r->drawString(state,false,x+16,y+82,16,peach,w-105);
}
enum Icon {Pulse,Cell,Chip,Alert,Tick,Undo,Data};
inline void glyph(R *r,Icon type,int x,int y,C c){
    auto line=[&](int a,int b,int d,int e){
        for(int i=0;i<2;i++)r->drawLine(x+a,y+b+i,x+d,y+e+i,c);
    };
    if(type==Cell){
        line(0,-5,17,-5);line(0,5,17,5);
        for(int i:{0,16})r->drawRect(x+i,y-5,2,11,c);
        r->drawRect(x+19,y-2,2,5,c);r->drawRect(x+4,y-2,7,6,c);
    }else if(type==Pulse){
        line(0,0,4,0);line(4,0,8,-7);line(8,-7,12,7);line(12,7,16,0);line(16,0,20,0);
    }else if(type==Tick){
        line(1,0,7,6);line(7,6,19,-6);
    }else if(type==Undo){
        line(1,-3,7,-9);line(1,-3,7,3);line(1,-3,17,-3);line(17,-3,17,6);line(10,6,17,6);
    }else if(type==Alert){
        r->drawCircle(x+10,y-2,6,false,c);line(3,4,17,4);line(9,7,11,7);
    }else if(type==Data){
        for(int i=0;i<4;i++)r->drawRoundedRect(x+1+i%2*10,y-8+i/2*10,7,7,2,c);
    }else for(int i=0;i<3;i++)r->drawRoundedRect(x+i*7,y+2-5*i,5,6+5*i,1,c);
}
inline void card(R *r,int x,int y,int w,int h,bool on,Icon symbol,const std::string& name,const std::string& value){
    auto accent=symbol==Cell||symbol==Alert?peach:symbol==Chip?ice:mint;
    r->drawRoundedRect(x+1,y+2,w-2,h-4,9,on?mint:navy);
    glyph(r,symbol,x+13,y+h/2,on?dark:accent);
    int split=value.empty()?w-8:w*54/100;
    r->drawString(name,false,x+44,y+h/2+6,18,on?dark:pale,split-47);
    if(!value.empty())r->drawString(value,false,x+split,y+h/2+6,17,on?dark:
        value[0]=='~'?dim:accent,w-split-7);
}
}
class Item final:public tsl::elm::ListItem{
    skin::Icon icon;
public:
    explicit Item(const char *name,skin::Icon i):ListItem(name,"",true),icon(i){}
    void draw(tsl::gfx::Renderer *r)override{
        skin::card(r,getX(),getY(),getWidth(),getHeight(),hasFocus(),icon,getText(),getValue());
    }
};
