#pragma once
#include <vector>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
using u32=uint32_t;
#define RGBA8_MAXALPHA(r,g,b) (u32((r)&255)|(u32((g)&255)<<8)|(u32((b)&255)<<16)|0xff000000u)
#define PIXEL_FORMAT_RGBA_8888 1
#define R_FAILED(r) ((r)!=0)
struct Framebuffer {std::vector<u32> v;unsigned w=0,h=0;};
inline void* nwindowGetDefault(){return nullptr;}
inline int framebufferCreate(Framebuffer* f,void*,unsigned w,unsigned h,unsigned,unsigned){f->w=w;f->h=h;f->v.resize((size_t)w*h);return 0;}
inline int framebufferMakeLinear(Framebuffer*){return 0;}
inline void* framebufferBegin(Framebuffer* f,u32* stride){*stride=f->w*4;return f->v.data();}
inline void framebufferEnd(Framebuffer* f){if(auto p=getenv("BJUS_UI_OUTPUT")){FILE* o=fopen(p,"wb");if(o){fprintf(o,"P6\n%u %u\n255\n",f->w,f->h);for(auto pix:f->v){unsigned char b[3]={(unsigned char)pix,(unsigned char)(pix>>8),(unsigned char)(pix>>16)};fwrite(b,1,3,o);}fclose(o);}}}
inline void framebufferClose(Framebuffer* f){f->v.clear();}
inline void consoleInit(void*){}
