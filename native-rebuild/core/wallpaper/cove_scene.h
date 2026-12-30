#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
namespace lume::wallpaper::scene {
constexpr double Tau=6.283185307179586;
inline double clamp01(double v){return std::max(0.,std::min(1.,v));}
inline unsigned mix(unsigned a,unsigned b,double k){
    const unsigned f=unsigned(clamp01(k)*256),g=256-f;
    return (((a&0xff00ff)*g+(b&0xff00ff)*f)>>8&0xff00ff) | (((a&0xff00)*g+(b&0xff00)*f)>>8&0xff00);
}
inline double seed(unsigned x){
    x=(x^61)^(x>>16);x*=9;x^=x>>4;x*=0x27d4eb2d;x^=x>>15;
    return (x&0xffffff)/16777216.;
}
inline void Draw(unsigned* data,int w,int h,int mode,double t,double mx,double my,double beat,int hour){
    // A complete cycle is seamless, including every glint and star.
    const bool bay=mode==1, pulse=mode==3;
    const double day=bay?clamp01((std::cos((hour-13)*Tau/24)+.4)*.82):0;
    const unsigned top=bay?mix(0x171c49,0x297ac3,day):pulse?0x130f30:0x030b28;
    const unsigned middle=bay?mix(0x985c98,0x90ccf1,day):pulse?0x442055:0x152957;
    const unsigned rim=bay?mix(0xffaa7f,0xffe5ba,day):pulse?0xf78097:0x297a98;
    const int horizon=int(h*(.632+.028*(my-.5)));
    for(int y=0;y<h;y++){
        double v=double(y)/h;
        unsigned c=y<horizon? (v<.42?mix(top,middle,v/.42):mix(middle,rim,(v-.42)/.22)):
            mix(mix(rim,middle,.46),top,std::sqrt(double(y-horizon)/(h-horizon)));
        std::fill_n(data+y*w,w,c);
    }
    auto dot=[&](int x,int y,int r,unsigned c,double a){
        for(int j=std::max(0,y-r);j<=std::min(h-1,y+r);++j){
            for(int i=std::max(0,x-r);i<=std::min(w-1,x+r);++i){
                double q=1.-double((i-x)*(i-x)+(j-y)*(j-y))/(r*r+1.);
                if(q>0)data[j*w+i]=mix(data[j*w+i],c,q*q*q*a);
            }
        }
    };
    const int sx=int(w*(.67+.09*(mx-.5))),sy=int(h*(.376+.055*(my-.5)));
    const double r=std::min(double(h),double(w)*1.6)*(.071+(pulse?.044*beat:0.));
    if(!bay){
        for(int x=0;x<w;x++){
            double u=double(x)/w;
            for(int band=0;band<2;++band){
                double f=std::sin(8*u+t+band*2+mx)*.058+std::cos(15*u-t*2+band)*.032;
                int base=int(h*(.3+f+band*.14+.065*(my-.5)));
                double k=.4+.25*std::sin(11*u+t)+.03*std::sin(x*.3+t);
                if(pulse)k+=beat*.36;
                unsigned color=pulse?(band?0xf771ac:0x916dfd):(band?0x56e5dd:0x7183fc);
                const int span=int(h*(.245+.045*std::sin(u*16+t)));
                for(int j=std::max(0,base-span);j<std::min(horizon,base+span/6);++j){
                    double a=1-std::abs(double(j-base)/span)*(j>base?6.:1.);
                    data[j*w+x]=mix(data[j*w+x],color,k*a*a*.74);
                }
            }
        }
    }
    for(unsigned i=0;i<350;++i){
        double z=seed(i+282);
        int x=int(w*std::fmod(seed(i)+.09*(mx-.5)*z+1.,1.));
        int y=int(h*(seed(i+675)*.57+.05*(my-.5)*z));
        dot(x,y,1+int(h*.0027*z),0xfff7df,(1-day)*(.48+.35*std::sin(t*(1+i%3)+i))*(.28+z));
    }
    dot(sx,sy,int(r*3.5),bay?0xffc179:0xffbcdc,.52);
    for(int y=int(sy-r);y<=int(sy+r);++y){
        int dx=int(std::sqrt(std::max(0.,r*r-(y-sy)*(y-sy))));
        if(y>=0&&y<h) std::fill(data+y*w+std::max(0,sx-dx),data+y*w+std::min(w,sx+dx),mix(0xfffee9,bay?0xffdf9e:0xffb7d3,(y-sy+r)/(2*r)));
    }
    for(int layer=0;layer<4;++layer){
        unsigned color=mix(middle,0x051228,.23+layer*.235);
        for(int x=0;x<w;++x){
            double u=double(x)/w+.027*layer*(mx-.5);
            double a=.055*std::sin(7*u+layer*4)+.027*std::sin(18*u+layer)+.013*std::cos(u*39+layer)+.003*std::cos(u*230+layer);
            int edge=int(horizon-h*(.142+a-.036*layer+.044*(.5-my)-.065*std::cos(5*u+2)));
            for(int j=std::max(0,edge);j<horizon;++j)data[j*w+x]=color;
        }
    }
    for(int y=horizon;y<h;++y){
        const double v=double(y-horizon)/(h-horizon);
        const double phase=v*140+std::sin(v*57+t)*2-t*3;
        unsigned c=mix(data[y*w],rim,.085*std::sin(phase)+.09);
        std::fill_n(data+y*w,w,c);
        int center=sx+int(w*(.016*std::sin(phase)+.027*std::cos(phase*2+t)));
        int width=int(r*(.38+v)*(.62+.5*std::sin(phase)));
        for(int x=std::max(0,center-width);x<std::min(w,center+width);++x)
            data[y*w+x]=mix(c,0xffe0b2,(.48+.5*std::sin(phase))*(1-v)*.9);
        for(unsigned k=0;k<5;++k){
            int x=int(w*seed(y*13+k));int length=1+int(w*.052*(.06+v)*seed(y*5+k));
            std::fill_n(data+y*w+x,std::min(w-x,length),mix(c,top,.24+.23*std::sin(t+k*8+y)));
        }
    }
    if(pulse){
        for(unsigned i=0;i<94;++i){
            double u=std::fmod(seed(i)+1.+t/Tau,1.);
            double p=seed(i+700);
            dot(int(w*p),int(h*(1-u)),int(2+h*.009*seed(i+300)*(1+beat)),0xffdeb1,std::sin(u*3.14159)*(.52+.48*beat));
        }
    }
}
}
