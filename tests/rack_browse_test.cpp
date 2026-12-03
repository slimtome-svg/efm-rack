#include "../src/module.cpp"
#include <cassert>
#include <iostream>
int main(int argc,char **argv){
 rack::Context ctx;rack::contextSet(&ctx);
 Plugin plugin;plugin.path="package/FM1Rack";pluginInstance=&plugin;
 std::string name=argv[1];
 auto bytes=FM1::readBytes(plugin.path+"/Firmwares/"+name+".fwsc");
 FM1 m; m.stop=true;m.worker.join();m.worker=std::thread([]{});
 assert(m.load(name,bytes));Screen browser;browser.m=&m;browser.box.size={287,121};browser.step();
 const char *host=m.catalog?m.catalog->hostFile:FM1::hostProfile(m.nativeCatalog);
 auto runtime=host?FM1::readBytes(plugin.path+"/res/host/"+host):bytes;
 auto reference=fm_open(runtime.data(),runtime.size(),nullptr,0,240);assert(reference);
 if(m.dreams || m.juno106){fm_usb(reference);fm_usb(m.core);}
 int played=0;
 auto advance=[&](int n){
   while(n--){
     const int16_t *a,*b;int ac=fm_step(m.core,&a),bc=fm_step(reference,&b);
     assert(ac>=0 && ac==bc && (!ac || std::memcmp(a,b,ac*4)==0));
     for(int j=0;j<2*ac;j++) if(a[j]){played++;break;}
   }
 };
 advance(name.find("bubba")==0 ? 115000 : 68000);
 auto tap = [&](int key) {
   fm_key(reference,key,true); fm_key(m.core,key,true); advance(1200);
   fm_key(reference,key,false); fm_key(m.core,key,false); advance(1200);
 };
 if (name.find("baile")==0) tap(8);
 if (name.find("tribe")==0 || name.find("bubba")==0 || name.find("baile")==0 || name.find("hera")==0) {
   tap(12); fm_key(reference,21,true); fm_key(m.core,21,true);
 }

 for(int b:{0xfa,0x90,60,110,0x99,36,102}){fm_byte(reference,b);fm_byte(m.core,b);}
 advance(2000);
 browser.clickList({5,41});assert(browser.presetsOpen);
 played=0;
 int groups=browser.native?browser.native->groups.size():browser.bankGroups.size(); assert(groups);
 for(int g=0;g<groups;g++){
   browser.groupOffset=g;browser.clickList({5,27});assert(browser.category==g && browser.presetOffset==0);
   assert(m.requestedSlot==-1 && m.selectedNative==-1 && m.program==-1 && !m.panelKeys && !m.longPanelKeys && m.events.empty());
   for (int beat=0;beat<4;beat++){
     fm_byte(reference,0xf8);fm_byte(m.core,0xf8);m.advancePreset();advance(280);
   }
 }
 std::array<uint16_t,57600>a,b;fm_lcd(reference,a.data());fm_lcd(m.core,b.data());assert(a==b);
 // Check all selectable rows use the matching action, including banks and native pages.
 int slots=0,actions=0;
 for(int g=0;g<groups;g++){
   browser.groupOffset=g;browser.clickList({5,27});
   int count=browser.native?browser.native->groups[g].items.size():browser.bankSlots[g].size();
   for(int i=0;i<count;i++){
     browser.presetOffset=i;
     auto item=browser.native?browser.native->groups[g].items[i]:native_browser::Item{"",browser.bankSlots[g][i],3};
     browser.clickList({100,27});
     if(item.action==3){char label[16]{}; if(fm_slot_access(m.core,item.id,label)>=2){assert(m.requestedSlot==-1 && !browser.slotHint.empty());slots++;continue;}assert(m.requestedSlot==item.id);m.requestedSlot=-1;slots++;}
     else {assert(m.requestedSlot==-1);++actions;
       if(item.action==0) assert(m.panelKeys.exchange(0)==(1u<<item.id));
       if(item.action==2) assert(m.longPanelKeys.exchange(0)==(1u<<item.id));
       assert(item.action>=-1 && item.action<=2);
     }
   }
 }
 fm_free(reference);std::cout<<"PASS "<<name<<" groups="<<groups<<" selections="<<slots<<" native="<<actions<<" audio="<<played<<std::endl;
}
