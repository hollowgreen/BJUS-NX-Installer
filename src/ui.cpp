#include "ui.hpp"
#include "font_data.hpp"
#ifdef BJUS_UI_HOST_TEST
#include "../tests/ui_host_shim.hpp"
#else
#include <switch.h>
#endif
#include <zlib.h>
#include <vector>
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <cstring>
namespace bjus {
namespace {
constexpr int W=1280,H=720;
constexpr u32 rgb(int r,int g,int b){return RGBA8_MAXALPHA(r,g,b);}
constexpr u32 cyan=rgb(66,209,246),white=rgb(238,247,255),muted=rgb(144,174,195),panel=rgb(18,37,56),edge=rgb(45,75,97),green=rgb(101,220,145),dark=rgb(9,20,35);
BatteryState battery;
Framebuffer fb{};bool enabled=false;u32* pixels=nullptr;unsigned stride=0;
struct Font{unsigned w,h;const uint8_t* adv;std::vector<uint8_t> bitmap;};
Font a{},b{},c{};
bool load(Font& f,unsigned w,unsigned h,unsigned raw,const uint8_t* adv,const uint8_t* compressed,size_t bytes){
 f.w=w;f.h=h;f.adv=adv;f.bitmap.resize(raw);uLongf len=raw;
 return uncompress(f.bitmap.data(),&len,compressed,bytes)==Z_OK&&len==raw;
}
void rect(int x,int y,int w,int h,u32 color){
 if(!pixels)return;
 const int x1=std::max(0,x),x2=std::min(W,x+w),y1=std::max(0,y),y2=std::min(H,y+h);if(x2<=x1||y2<=y1)return;
 for(int yy=y1;yy<y2;++yy)std::fill(pixels+yy*stride+x1,pixels+yy*stride+x2,color);
}
void rounded(int x,int y,int w,int h,int r,u32 color){
 if(w<r*2||h<r*2){rect(x,y,w,h,color);return;}rect(x,y+r,w,h-2*r,color);
 for(int i=0;i<r;++i){int dx=r-(int)std::sqrt((double)r*r-(r-i-1)*(r-i-1));rect(x+dx,y+i,w-2*dx,1,color);rect(x+dx,y+h-1-i,w-2*dx,1,color);}
}
void card(int x,int y,int w,int h,u32 fill=panel,u32 border=edge){rounded(x,y,w,h,12,border);rounded(x+2,y+2,w-4,h-4,10,fill);}
int chars(const std::string&s,size_t& i){
 unsigned ch=(unsigned char)s[i++];if(ch<128)return ch;if(ch>=0xc2&&ch<=0xc3&&i<s.size()){unsigned b=(unsigned char)s[i++];return ((ch&31)<<6)|(b&63);}return '?';
}
int width(const Font& f,const std::string&s){int x=0;for(size_t i=0;i<s.size();){int ch=chars(s,i);if(ch<32||ch>255)ch='?';x+=f.adv[ch-32];}return x;}
void text(Font& f,int x,int y,const std::string&s,u32 color,int limit=W){
 const int origin=x;for(size_t i=0;i<s.size();){int ch=chars(s,i);if(ch<32||ch>255)ch='?';int index=ch-32;if(x-origin+f.adv[index]>limit)break;const uint8_t* data=f.bitmap.data()+index*f.w*f.h;
  for(unsigned yy=0;yy<f.h;++yy){int py=y+(int)yy;if(py<0||py>=H)continue;for(unsigned xx=0;xx<f.w;++xx){int px=x+(int)xx;if(px<0||px>=W)continue;unsigned alpha=data[yy*f.w+xx];if(!alpha)continue;auto& dst=pixels[py*stride+px];unsigned r=(((color&255)*alpha)+((dst&255)*(255-alpha)))/255;unsigned g=((((color>>8)&255)*alpha)+(((dst>>8)&255)*(255-alpha)))/255;unsigned b=((((color>>16)&255)*alpha)+(((dst>>16)&255)*(255-alpha)))/255;dst=rgb(r,g,b);}}
  x+=f.adv[index];}
}
void wrap(Font& f,int x,int y,std::string msg,u32 color,int max,int lines=4){
 for(int n=0;n<lines&&!msg.empty();++n){size_t cut=msg.size();while(cut>1&&width(f,msg.substr(0,cut))>max)--cut;if(cut<msg.size()){size_t sp=msg.rfind(' ',cut);if(sp!=std::string::npos&&sp>0)cut=sp;}text(f,x,y,msg.substr(0,cut),color,max);y+=f.h+4;msg.erase(0,cut);while(!msg.empty()&&msg[0]==' ')msg.erase(0,1);}
}
void battery_widget(){
 const bool known=battery.percent>=0&&battery.percent<=100;
 u32 color=!known?muted:battery.percent<=15?rgb(255,155,78):battery.charge==ChargeState::Charging?green:cyan;
 card(778,17,247,75,dark,edge);
 rounded(794,29,51,26,5,color);rounded(797,32,45,20,3,dark);rect(846,36,5,12,color);
 if(known&&battery.percent>0)rect(800,35,std::max(1,39*battery.percent/100),14,color);
 text(b,861,20,known?std::to_string(battery.percent)+"%":"--%",white,153);
 const char* label=battery.charge==ChargeState::Charging?"Carregando":battery.charge==ChargeState::Connected?"Conectado":battery.charge==ChargeState::Unplugged?"Na bateria":"Sem leitura";
 text(a,795,55,label,color,215);
}
bool begin(const std::string& subtitle){
 if(!enabled)return false;u32 sb=0;pixels=(u32*)framebufferBegin(&fb,&sb);if(!pixels){framebufferClose(&fb);enabled=false;consoleInit(nullptr);return false;}stride=sb/4;
 for(int y=0;y<H;++y){const int shade=y/72;std::fill(pixels+y*stride,pixels+y*stride+W,rgb(7+shade,18+shade,32+2*shade));}
 // Original subdued diagonal accents.
 for(int y=0;y<H;++y){int x=1080-y/3;rect(x,y,W-x,1,rgb(10,29,47));rect(x-10,y,3,1,rgb(24,65,88));}
 rect(0,0,W,5,cyan);rect(0,105,W,1,edge);
 text(c,48,20,"BJUS NX",white);text(a,50,74,subtitle,muted);
 battery_widget();rounded(1040,33,193,49,20,edge);rounded(1042,35,189,45,18,dark);text(a,1062,42,"VERSÃO 0.1.4",cyan);return true;
}
void end(const std::string& hint){
 rect(0,650,W,70,dark);rect(0,650,W,2,edge);text(a,50,669,hint,white);framebufferEnd(&fb);pixels=nullptr;
}
std::string fixed(double v,const char* unit){char s[64];snprintf(s,sizeof s,"%.2f %s",v,unit);return s;}
void metric(int x,int y,int w,const std::string& label,const std::string& val){card(x,y,w,119);text(a,x+22,y+15,label,muted,w-36);text(b,x+22,y+52,val,white,w-36);}
}
void Ui::setBattery(BatteryState value){battery=value;}
bool Ui::init(){
 try{
 if(!load(a,fonts::small_w,fonts::small_h,fonts::small_raw,fonts::small_adv,fonts::small_data,sizeof fonts::small_data)||!load(b,fonts::medium_w,fonts::medium_h,fonts::medium_raw,fonts::medium_adv,fonts::medium_data,sizeof fonts::medium_data)||!load(c,fonts::large_w,fonts::large_h,fonts::large_raw,fonts::large_adv,fonts::large_data,sizeof fonts::large_data))return false;
 }catch(...){return false;}
 auto win=nwindowGetDefault();
#ifndef BJUS_UI_HOST_TEST
 if(!win)return false;
#endif
 if(R_FAILED(framebufferCreate(&fb,win,W,H,PIXEL_FORMAT_RGBA_8888,2)))return false;
 if(R_FAILED(framebufferMakeLinear(&fb))){framebufferClose(&fb);return false;}
 enabled=true;return true;
}
void Ui::close(){if(enabled){framebufferClose(&fb);enabled=false;}pixels=nullptr;}
bool Ui::graphical()const{return enabled;}
bool Ui::menu(int selected,bool ready,bool pending,const std::string& version,uint64_t free,bool title,unsigned connections){
 if(!begin("CENTRAL DE INSTALAÇÃO   /   NINTENDO SWITCH"))return false;
 const char* titlev[]={"Baixar jogo","Atualizar jogo / retomar","Jogar","Verificar arquivos","Atualizar aplicativo","Sair"};
 const char* sub[]={"Instale os arquivos originais","Continue ou baixe somente o que mudou","Abra o motor Ikemen NX","Repare arquivos ausentes ou corrompidos","Nova versao pelo GitHub","Fechar o launcher"};
 const char* marks[]={"01","02","03","04","05","06"};
 for(int i=0;i<6;++i){int y=132+i*80;bool sel=i==selected;u32 fill=sel?rgb(20,65,86):panel;card(47,y,620,69,fill,sel?cyan:edge);if(sel)rect(49,y+12,5,45,cyan);text(b,66,y+12,marks[i],sel?cyan:muted);text(b,125,y+6,titlev[i],i==2&&!ready?muted:white,510);text(a,125,y+36,sub[i],sel?white:muted,510);}
 card(692,132,541,469);text(a,720,152,"ESTADO DO JOGO",muted);
 text(c,720,190,pending?"INTERROMPIDO":ready?"PRONTO":"NÃO INSTALADO",pending?rgb(255,187,90):ready?green:cyan,490);
 text(a,722,259,"Versão do jogo",muted);text(b,722,288,version,white);
 rect(720,339,482,1,edge);metric(720,356,232,"ESPACO LIVRE",fixed(free/1073741824.,"GiB"));metric(964,356,237,"CONEXOES",connections==0?"AUTO / 3-10":connections==10?"TURBO / 10":connections==3?"RAPIDO / 3":"NORMAL / 1");
 text(a,720,500,title?"Modo título: OK":"Abra em modo titulo para jogar.",title?green:rgb(255,187,90),490);
 text(a,720,540,"Projeto nao oficial  |  Ikemen NX",muted,490);
 end("D-PAD Selecionar     A Confirmar     Y Alterar modo download     + Sair");return true;
}
bool Ui::progress(const Progress& p,const RateEstimator& rate){
 if(!begin("DOWNLOAD   /   VERIFICACAO DE ARQUIVOS"))return false;
 card(47,136,1186,465);text(c,80,158,p.phase,white,1118);text(a,82,225,p.file,muted,1100);
 double frac=p.total?std::clamp((double)p.done/p.total,0.,1.):0.;
 rounded(82,278,1115,33,14,dark);if(frac>0)rounded(82,278,std::max(3,(int)(1115*frac)),33,14,cyan);
 text(b,82,325,std::to_string((int)(100*frac))+"%   |   "+std::to_string(p.index)+" / "+std::to_string(p.count)+" arquivos",white);
 if(p.net_stats){
  metric(82,401,349,"VELOCIDADE",rate.valid()?fixed(rate.bytes_per_second()/1000000.,"MB/s"):"Calculando...");
  metric(448,401,349,"TEMPO RESTANTE",rate.eta(p.net_remaining));
  metric(815,401,382,"DADOS RESTANTES",fixed(p.net_remaining/1073741824.,"GiB"));
  text(a,82,548,"Concluido no plano: "+fixed(p.done/1073741824.,"GiB")+" / "+fixed(p.total/1073741824.,"GiB"),muted);
 }else if(p.phase=="Baixando arquivos"||p.phase=="Baixando motor"||p.phase=="Baixando aplicativo")text(b,82,400,fixed(p.done/1073741824.,"GiB")+" / "+fixed(p.total/1073741824.,"GiB"),white);
 else text(a,82,399,"Conferindo integridade e preparando os dados...",muted);
 end(p.phase=="Instalando arquivos"?"Aguarde. Nao retire o microSD.":"B Pausar download   |   Os arquivos baixados ficam no cartao");return true;
}
bool Ui::confirm(const Progress& p,uint64_t free){
 if(!begin("CONFIRMAR OPERACAO"))return false;
 card(100,130,1080,462);bool app=p.phase.rfind("Atualizar aplicativo",0)==0;text(c,134,159,p.phase,white,1000);
 metric(134,243,317,"ARQUIVOS",std::to_string(p.index));metric(465,243,317,"A BAIXAR",app?fixed(p.done/1000000.,"MB"):fixed(p.done/1073741824.,"GiB"));metric(796,243,350,"LIVRE NO SD",fixed(free/1073741824.,"GiB"));
 wrap(a,134,404,app?"Atualizacao do launcher pelo GitHub. Dados do jogo e downloads parciais serao preservados.":"Dados do servidor original do BJUS. O motor Ikemen NX e experimental; lutas e modos especiais ainda precisam de teste no Switch.",muted,990);
 end("A Confirmar   |   B Voltar");return true;
}
bool Ui::dialog(const std::string& title,const std::string& message){
 if(!begin("INFORMACOES DO LAUNCHER"))return false;
 card(110,167,1060,370);text(c,150,194,title,white,965);wrap(b,150,280,message,muted,960,5);end("A ou B Voltar");return true;
}
}
