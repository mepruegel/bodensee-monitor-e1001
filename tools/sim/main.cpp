#include "stub.h"
#include "../../esphome/bodensee_layout.h"
using namespace esphome::display;
using namespace bodensee;

int main(int argc,char**argv){
  static BaseFont f19(19,800), f13(13,600), f12(12,800), f11(11,600), f10(10,400),
    f34(34,800), f40(40,800), f24(24,800), f18(18,600), f16(16,800), f9(9,400),
    f8(8,400), f12r(12,400), f10b(10,700), f9b(9,800),
    f11b(11,700), f11r(11,400);
  F = { &f19,&f12,&f13,
        &f16,&f12,&f10,&f11,&f34,
        &f10b,&f24,&f16,&f10,
        &f10b,&f40,&f18,&f13,&f10,
        &f11b,&f16,&f11r };

  for(int i=0;i<SCENARIO_N;i++){
    load_scenario(i);
    Display d(800,480);
    draw_all(d);
    char p[256]; snprintf(p,sizeof(p),"%s/scen_%d_%s.pgm",argv[1],i,SCENARIOS[i].key);
    d.write_pgm(p);
    printf("%-12s pegel=%5.2f diff=%+4d trend=%+3d wt13=%5.1f  zonen=%d/%d/%d\n",
      SCENARIOS[i].key, g_state.pegel, g_state.diff, g_state.trend, g_state.wt[13],
      g_state.z[0].status,g_state.z[1].status,g_state.z[2].status);
  }
  // Invertiert gegenprüfen
  g_invert=true; load_scenario(4);
  Display d(800,480); draw_all(d);
  char p[256]; snprintf(p,sizeof(p),"%s/scen_invert.pgm",argv[1]); d.write_pgm(p);
  printf("invertiert geschrieben\n");
  return 0;
}
