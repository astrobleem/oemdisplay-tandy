"""Drive guarded PC1512 panning through actual Start and BUTTON messages."""
from pathlib import Path
import argparse
p = argparse.ArgumentParser(description=__doc__)
p.add_argument("pan_witness", type=Path)
p.add_argument("output", type=Path)
v = p.parse_args()
s=v.pan_witness.read_text('latin1')
s=s.replace('static int origins[]={0,8,320,320,0,640};','static int origins[]={0,0,320,320,0,640,0,640};\nstatic HWND tstart,panwin;\nstatic int arrowFrom,arrowTo,arrowY;')
s=s.replace('static char chars[]="Pan123";','static char chars[]="PanMenus";')
x=s.index('LONG FAR PASCAL Witness(HWND h',s.index('static int verify('))
s=s[:x]+(Path(__file__).with_name('PANMENUTEST.C')).read_text()+'\n'+s[x:]
a=s.index('      origin=origins[round];\n      if(!pan(');b=s.index('      expected[round]',a)
s=s[:a]+'''
      tstart=FindWindow("TandyStart",NULL);
      if(!IsWindow(tstart)){done(0);break;}
      if(round==0||round==1||round==3||round==6||round==7){
        if(round==3){
          if(!visibleStart(320,1)){done(0);break;}
          print("NATIVE START BUTTON visible in right crop\\r\\n");
        }else{
          SetActiveWindow(tstart);SetFocus(tstart);
          if(!menuKey(VK_F10)){done(0);break;}
        }
        advance(5);break;
      }
      if(!(panwin=FindWindow("P15PanPanel",NULL))||
         !panelButton(round==2?502:round==4?501:503)){done(0);break;}
      advance(8);break;
    case 5:
      if(menus()!=1)break;
      if(!menuKey('E')){done(0);break;}advance(6);break;
    case 6:
      if(menus()!=2)break;
      if(!menuKey('Y')){done(0);break;}advance(7);break;
    case 7:
      if(menus()!=3)break;
      if((round==1||round==3||round==7) && IsWindowVisible(FindWindow("P15PanPanel",NULL))){
        print("Topmost pan panel masked Start menu\\r\\n");done(0);break;
      }
      if(!menuKey((round==1||round==3)?'O':'P')){done(0);break;}advance(8);break;
    case 8:
      if(menus()!=0 || ticks<5 ||
         GetUpdateRect(leftw,&r,FALSE) || GetUpdateRect(rightw,&r,FALSE))break;
      origin=origins[round];
      if(pan(2)!=(WORD)(origin==640?0xffff:origin))break;
      if(!panelGeometry(origin)||!verify(origin)){pan(1100);done(0);break;}
''' + s[b:]
s=s.replace('if(++round<6){advance(1);break;}','if(++round<8){advance(1);break;}')
s=s.replace('if(!verify(origin)){pan(1100);done(0);break;}',
 'if(!visibleStart(origin==640?0:origin,0)||!verify(origin)){pan(1100);done(0);break;}')

v.output.write_bytes(s.replace('\n','\r\n').encode('latin1'))
