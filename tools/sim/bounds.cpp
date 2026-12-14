// Prüft, ob Texte aus ihrem Bereich laufen (deutsche Wörter sind lang).
#include "stub.h"
#include "../../esphome/bodensee_layout.h"
using namespace esphome::display;
using namespace bodensee;
int main(){
  static BaseFont f19(19,800),f13(13,600),f12(12,800),f11(11,600),f10(10,400),
    f34(34,800),f40(40,800),f24(24,800),f18(18,600),f16(16,800),f9(9,400),
    f8(8,400),f12r(12,400),f10b(10,700),f9b(9,800);
  F={&f19,&f12,&f13,&f12,&f12,&f10,&f11,&f34,&f10b,&f24,&f16,&f10,
     &f10b,&f40,&f18,&f13,&f10,&f9b,&f16,&f9};
  int bad=0;
  for(int i=0;i<SCENARIO_N;i++){
    load_scenario(i); Display d(800,480); draw_all(d);
    for(auto&t:d.texts()){
      int r=t.x+t.w;
      // rechte Spalte beginnt bei 546; Karte/Vorhersage dürfen da nicht rein
      bool over_right = r>797;
      bool col_clash = (t.x<546 && r>544);
      bool below = t.y+t.h>480;
      if(over_right||col_clash||below){
        printf("%-11s %-28s x=%3d..%3d y=%3d %s\n",SCENARIOS[i].key,t.s.c_str(),
          t.x,r,t.y, over_right?"RECHTS RAUS":col_clash?"IN SPALTE":"UNTEN RAUS");
        bad++;
      }
    }
  }
  printf("\n%s (%d Probleme)\n", bad?"PROBLEME":"alle Texte im Rahmen", bad);
  return 0;
}
