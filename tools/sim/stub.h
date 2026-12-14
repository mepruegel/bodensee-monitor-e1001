// Minimaler Nachbau der ESPHome-Display-API, damit die Zeichenlogik am PC
// getestet und als PNG ausgegeben werden kann.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

struct Color { uint8_t r,g,b; bool operator==(const Color&o) const {return r==o.r&&g==o.g&&b==o.b;} };
static const Color COLOR_ON{0,0,0};
static const Color COLOR_OFF{255,255,255};

namespace esphome {
namespace display {

enum class TextAlign {
  TOP=0x00, CENTER_VERTICAL=0x01, BASELINE=0x02, BOTTOM=0x04,
  LEFT=0x00, CENTER_HORIZONTAL=0x08, RIGHT=0x10,
  TOP_LEFT=0x00, TOP_CENTER=0x08, TOP_RIGHT=0x10,
  CENTER_LEFT=0x01, CENTER=0x09, CENTER_RIGHT=0x11,
  BASELINE_LEFT=0x02, BASELINE_CENTER=0x0A, BASELINE_RIGHT=0x12,
  BOTTOM_LEFT=0x04, BOTTOM_CENTER=0x0C, BOTTOM_RIGHT=0x14,
};

// Ersatzschrift: feste Zeichenbreite, nur zur Größen- und Layoutprüfung
class BaseFont {
 public:
  explicit BaseFont(int size, int weight=400) : size_(size), weight_(weight) {}
  int size() const { return size_; }
  // grobe mittlere Zeichenbreite von Inter/Roboto
  int advance() const { return (int)std::lround(size_*0.55 + (weight_>=700?size_*0.03:0)); }
 private:
  int size_, weight_;
};

class Display {
 public:
  Display(int w,int h):w_(w),h_(h),px_(w*h,255) {}
  int get_width() const {return w_;} int get_height() const {return h_;}

  void draw_pixel_at(int x,int y,Color c){ if(x<0||y<0||x>=w_||y>=h_)return; px_[y*w_+x]=c.r; }
  void fill(Color c){ std::fill(px_.begin(),px_.end(),c.r); }

  void line(int x1,int y1,int x2,int y2,Color c=COLOR_ON){
    int dx=std::abs(x2-x1), sx=x1<x2?1:-1, dy=-std::abs(y2-y1), sy=y1<y2?1:-1, err=dx+dy;
    for(;;){ draw_pixel_at(x1,y1,c); if(x1==x2&&y1==y2)break; int e2=2*err;
      if(e2>=dy){err+=dy;x1+=sx;} if(e2<=dx){err+=dx;y1+=sy;} }
  }
  void horizontal_line(int x,int y,int w,Color c=COLOR_ON){ for(int i=0;i<w;i++)draw_pixel_at(x+i,y,c); }
  void vertical_line(int x,int y,int h,Color c=COLOR_ON){ for(int i=0;i<h;i++)draw_pixel_at(x,y+i,c); }
  void rectangle(int x,int y,int w,int h,Color c=COLOR_ON){
    horizontal_line(x,y,w,c); horizontal_line(x,y+h-1,w,c);
    vertical_line(x,y,h,c); vertical_line(x+w-1,y,h,c); }
  void filled_rectangle(int x,int y,int w,int h,Color c=COLOR_ON){
    for(int j=0;j<h;j++)horizontal_line(x,y+j,w,c); }
  void circle(int cx,int cy,int r,Color c=COLOR_ON){
    int x=-r,y=0,err=2-2*r; do{ draw_pixel_at(cx-x,cy+y,c); draw_pixel_at(cx-y,cy-x,c);
      draw_pixel_at(cx+x,cy-y,c); draw_pixel_at(cx+y,cy+x,c); r=err;
      if(r<=y)err+=++y*2+1; if(r>x||err>y)err+=++x*2+1; }while(x<0); }
  void filled_circle(int cx,int cy,int r,Color c=COLOR_ON){
    for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++) if(i*i+j*j<=r*r) draw_pixel_at(cx+i,cy+j,c); }
  void filled_triangle(int x1,int y1,int x2,int y2,int x3,int y3,Color c=COLOR_ON){
    int ymin=std::min({y1,y2,y3}), ymax=std::max({y1,y2,y3});
    for(int y=ymin;y<=ymax;y++){ float xs[3]; int n=0;
      auto edge=[&](int ax,int ay,int bx,int by){ if((ay>y)==(by>y))return;
        xs[n++]=ax+(float)(y-ay)*(bx-ax)/(float)(by-ay); };
      edge(x1,y1,x2,y2); edge(x2,y2,x3,y3); edge(x3,y3,x1,y1);
      if(n<2)continue; if(xs[0]>xs[1])std::swap(xs[0],xs[1]);
      for(int x=(int)std::ceil(xs[0]);x<=(int)std::floor(xs[1]);x++)draw_pixel_at(x,y,c); } }

  void get_text_bounds(int x,int y,const char*t,BaseFont*f,TextAlign,int*x1,int*y1,int*w,int*h){
    *x1=x;*y1=y;*w=utf8_len(t)*f->advance();*h=f->size(); }

  void print(int x,int y,BaseFont*f,Color c,TextAlign a,const char*t){
    int w=utf8_len(t)*f->advance(), h=f->size();
    int ax=(int)a&0x18, av=(int)a&0x07;
    if(ax==0x08)x-=w/2; else if(ax==0x10)x-=w;
    if(av==0x02)y-=h; else if(av==0x01)y-=h/2; else if(av==0x04)y-=h;
    // Als Platzhalterbalken zeichnen: prüft Position und Breite, nicht die Glyphen
    for(int i=0;i<w;i+=f->advance()) filled_rectangle(x+i+1,y+2,f->advance()-2,h-3,c);
    texts_.push_back({x,y,w,h,t});
  }
  struct T{int x,y,w,h;std::string s;};
  const std::vector<T>& texts() const {return texts_;}

  static int utf8_len(const char*s){ int n=0; for(;*s;s++) if((*s&0xC0)!=0x80)n++; return n; }

  void write_pgm(const char*path) const {
    FILE*f=fopen(path,"wb"); fprintf(f,"P5\n%d %d\n255\n",w_,h_);
    fwrite(px_.data(),1,px_.size(),f); fclose(f); }
 private:
  int w_,h_; std::vector<uint8_t> px_; std::vector<T> texts_;
};

}  // namespace display
}  // namespace esphome
