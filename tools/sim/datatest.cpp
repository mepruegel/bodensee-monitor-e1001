#include "stub.h"
#include "../../esphome/bodensee_data.h"
#include <string>
using namespace esphome::display;
using namespace bodensee;
#define CHK(c) do{ if(!(c)){ printf("FEHLER Zeile %d: %s\n",__LINE__,#c); bad++; } }while(0)
int main(){
  int bad=0;
  load_scenario(4);                       // Sommergewitter als Ausgang
  printf("vorher: pegel=%.2f zonen=%d/%d/%d\n",g_state.pegel,
    g_state.z[0].status,g_state.z[1].status,g_state.z[2].status);

  apply_conditions(2.82f, -1, 7.5f, "1,0,2", "5,3,8", "270,250,290",
                   "0,4 m","kein","gut","07:58 - 16:31","Sonntag, 14. Dezember","20:45");
  printf("nachher: pegel=%.2f diff=%d trend=%d wt13=%.1f zonen=%d/%d/%d bft=%d/%d/%d\n",
    g_state.pegel,g_state.diff,g_state.trend,g_state.wt[13],
    g_state.z[0].status,g_state.z[1].status,g_state.z[2].status,
    g_state.z[0].bft,g_state.z[1].bft,g_state.z[2].bft);
  CHK(g_state.pegel>2.81f && g_state.pegel<2.83f);
  CHK(g_state.trend==-1);
  CHK(g_state.z[0].status==1 && g_state.z[1].status==0 && g_state.z[2].status==2);
  CHK(g_state.z[2].bft==8);
  CHK(g_state.z[0].dir==270);
  CHK(std::string(g_state.waves)=="0,4 m");
  CHK(std::string(g_state.date)=="Sonntag, 14. Dezember");
  CHK(g_state.wt[13]>7.4f && g_state.wt[13]<7.6f);

  apply_forecast("HEUTE,rain,8,3,W 5 Bft - 4 mm|MONTAG,partly,6,1,NO 2 Bft|DIENSTAG,fog,5,0,O 1 Bft|MITTWOCH,snowy,2,-3,SW 3 Bft");
  for(int i=0;i<4;i++) printf("  %-9s icon=%d hi=%d lo=%d '%s'\n",
    g_state.fc[i].name,g_state.fc[i].icon,g_state.fc[i].hi,g_state.fc[i].lo,g_state.fc[i].detail);
  CHK(std::string(g_state.fc[0].name)=="HEUTE");
  CHK(g_state.fc[0].icon==IC_RAIN);
  CHK(g_state.fc[3].icon==IC_SNOW);
  CHK(g_state.fc[3].lo==-3);
  CHK(std::string(g_state.fc[2].detail)=="O 1 Bft");

  // Robustheit: leere und kaputte Eingaben duerfen nichts kaputtmachen
  float p=g_state.pegel;
  apply_conditions(NAN,NAN,NAN,"","","","","","","","","");
  CHK(g_state.pegel==p);
  apply_forecast("");
  apply_forecast("kaputt");
  apply_forecast("A,sun,1");                     // zu wenig Felder
  apply_conditions(NAN,NAN,NAN,"9,9,9","99,99,99","","","","","","","");
  CHK(g_state.z[0].status<=2 && g_state.z[0].bft<=12);
  printf("nach Muell: zonen=%d/%d/%d bft=%d name0='%s'\n",
    g_state.z[0].status,g_state.z[1].status,g_state.z[2].status,g_state.z[0].bft,g_state.fc[0].name);
  // ueberlange Eingaben
  std::string lang(300,'X');
  apply_conditions(NAN,NAN,NAN,"","","",lang,lang,lang,lang,lang,lang);
  CHK(strlen(g_state.waves)<sizeof(g_state.waves));
  CHK(strlen(g_state.date)<sizeof(g_state.date));
  printf("\n%s (%d Fehler)\n", bad?"PROBLEME":"alle Pruefungen bestanden", bad);
  return bad;
}
