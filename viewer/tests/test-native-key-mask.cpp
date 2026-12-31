#include "NgNativeKeyMask.h"
#include <QCoreApplication>
#include <QDirIterator>
#include <QDir>
#include <QTemporaryFile>
#include <cassert>
#include <cstdio>
int main(int argc,char** argv){
 QCoreApplication app(argc,argv);
 assert(ngkeys::binding("KEY_F8","Alt")==ngkeys::bitFor(8,true));
 assert(ngkeys::binding("KEY_F9","",true)==(ngkeys::bitFor(9,true)|ngkeys::bitFor(9,false)));
 assert(ngkeys::binding("KEY_F10","Shift")==0);
 assert(ngkeys::binding("KEY_F11","Ctrl")==0);
 assert(ngkeys::binding("KEY_Comma","Ctrl")==uint16_t(1u<<10));
 assert(ngkeys::binding("KEY_Period","Shift")==uint16_t(1u<<11));
 assert(ngkeys::binding("KEY_Comma","")==0);
 assert(ngkeys::binding("KEY_Period","",true)==uint16_t(1u<<11));
 assert(ngkeys::binding("KEY_Comma","Ctrl+Shift")==uint16_t(1u<<10));
 assert(ngkeys::unknownMask==0x1fff);
 assert(ngkeys::binding("KEY_Semicolon", "")==0);
 assert(ngkeys::binding("KEY_Semicolon", "",true)==uint16_t(1u<<12));
 for(auto m:{"Ctrl","Shift","Ctrl+Shift","Shift+Ctrl","Other"})assert(ngkeys::binding("KEY_Semicolon",m)==uint16_t(1u<<12));
 for(auto m:{"Alt","Ctrl+Alt","Shift+Alt"})assert(ngkeys::binding("KEY_Semicolon",m)==0);
 QTemporaryFile f; assert(f.open());
 f.write("<Config><Control><Type>Toggle</Type><KeyName>KEY_F8</KeyName><KeyModOnName>Alt</KeyModOnName></Control><Control><Type>Button</Type><KeyName>KEY_F9</KeyName></Control><Control><Type>Switcher</Type><KeyNameInc>KEY_F10</KeyNameInc><KeyModIncName>Shift</KeyModIncName><ResetKey>KEY_F11</ResetKey><ResetModkey>Alt</ResetModkey></Control><Control><Type>Axis</Type><PositionKeys>(KEY_F7;0),(KEY_F10;1)</PositionKeys><PositionModkey>Alt</PositionModkey></Control><Control><Type>Axis</Type><KeyNameInc>KEY_Semicolon</KeyNameInc><KeyModIncName>Ctrl</KeyModIncName></Control></Config>");
 f.flush(); CfgReader c;assert(c.load(f.fileName()));
 const auto expect=ngkeys::bitFor(8,true)|ngkeys::bitFor(9,true)|ngkeys::bitFor(9,false)|ngkeys::bitFor(11,true)|ngkeys::bitFor(7,true)|ngkeys::bitFor(10,true)|uint16_t(1u<<12);
 auto actual=ngkeys::fromConfig(c);printf("synthetic mask = %x expected %x\n",actual,expect);assert(actual==expect);
 const auto args=app.arguments();if(args.size()!=2){puts("Usage: test-native-key-mask <stock RRS 1.10 directory>");return 2;}
 QDirIterator it(QDir(args.at(1)).filePath("cfg/vehicles"), {"*iocontroller*.xml"}, QDir::Files, QDirIterator::Subdirectories);int n=0;
 while(it.hasNext()){auto path=it.next();CfgReader r;assert(r.load(path));auto mask=ngkeys::fromConfig(r);printf("%s mask %x\n",qPrintable(QFileInfo(path).fileName()),mask);assert(mask==0);++n;}
 assert(n==14);puts("PASS: actual CfgReader, 14 stock IOC files and custom Alt/plain/semicolon, button, reset and position assignments");
}
