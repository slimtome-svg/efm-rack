#include <patch.hpp>
#include "../src/module.cpp"
#undef NDEBUG
#include <cassert>
#include <iostream>

int main(int argc,char** argv) {
  assert(argc==5);
  rack::Context context;
  rack::contextSet(&context);
  rack::asset::systemDir=argv[1];
  rack::asset::userDir=argv[2];
  rack::asset::init();
  context.event = new rack::widget::EventState;
  context.engine = new rack::engine::Engine;
  context.history = new rack::history::State;
  context.patch = new rack::patch::Manager;
  settings::showTipsOnLaunch = false;
  rack::window::init();
  context.window = new rack::window::Window;
  glfwHideWindow(context.window->win);
  context.scene = new rack::app::Scene;
  std::cerr<<"Rack scene initialized"<<std::endl;
  Plugin plugin;
  plugin.path=argv[3];
  pluginInstance=&plugin;
  auto* m = new FM1;
  context.engine->addModule(m);
  auto* panel = new FM1Widget(m);
  context.scene->box.size={420,380};
  context.scene->addChild(panel);
  panel->screen->controlGroup=Screen::RoutingControls;
  assert(!m->slotChooser);
  auto* vg=context.window->vg;
  auto render=[&](const std::string& name) {
    glViewport(0,0,420,380);
    glClear(GL_COLOR_BUFFER_BIT|GL_STENCIL_BUFFER_BIT);
    widget::Widget::DrawArgs args{};
    args.vg=vg;
    args.clipBox={{0,0},{420,380}};
    nvgBeginFrame(vg,420,380,1);
    panel->draw(args);
    nvgEndFrame(vg);
    std::array<uint8_t,420*380*3> rgb;
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadPixels(0,0,420,380,GL_RGB,GL_UNSIGNED_BYTE,rgb.data());
    std::ofstream out(std::string(argv[4])+"/"+name+".ppm",std::ios::binary);
    out<<"P6\n420 380\n255\n";
    for(int y=379;y>=0;--y) out.write(reinterpret_cast<const char*>(rgb.data()+y*420*3),420*3);
    assert(out.good());
  };
  auto* screen=panel->screen;
  auto slot=[&](int n)->FM1& { return n?*m->ensureSecondSlot():*m; };
  auto boot=[&](FM1& e,int count) {
    for(int i=0;i<count;++i) {
      e.advancePreset();
      const int16_t* pcm;
      assert(fm_step(e.core,&pcm)>=0);
    }
    fm_lcd(e.core,e.lcd.data());
  };
  auto load=[&](FM1& e,const std::string& name) {
    assert(e.load(name+".fwsc",FM1::readBytes(plugin.path+"/Firmwares/"+name+".fwsc")));
    boot(e,75000);
  };
  for(int i=0;i<2;++i) {
    auto& e=slot(i);
    e.stop=true; e.worker.join(); e.worker=std::thread([]{});
  }
  m->openSlotChooser();
  load(slot(0),"FMini-1 2.6.0");
  render("overview-empty-b");
  assert(screen->overviewNames[0]=="FMini-1" && screen->overviewNames[1]=="Empty");
  load(slot(1),"Felucca 1.8.3");
  screen->overviewUpdate={};
  render("overview-different-engines");
  assert(screen->overviewNames[0]=="FMini-1" && screen->overviewNames[1]=="Felucca");
  load(slot(1),"FMini-1 2.6.0");
  screen->overviewUpdate={};
  render("overview-matching-engines");
  assert(screen->overviewNames[0]=="FMini-1" && screen->overviewNames[1]=="FMini-1");
  auto& b=slot(1);
  b.requestedSlot=25; b.quietSlices=0;
  boot(b,12000);
  assert(b.selectedNative==25);
  m->enterSlot(1);
  m->params[FM1::mixParam(0,FM1::MUTE)].setValue(1);
  m->openSlotChooser();
  screen->overviewUpdate={};
  render("overview-preset-focus-mute");
  assert(screen->overviewNames[0]=="FMini-1" && screen->overviewNames[1]=="FMini-1");
  load(slot(1),"Mutable Dreams 2.4");
  screen->overviewUpdate={};
  render("overview-long-name");
  assert(screen->overviewNames[1]=="Mutable Dreams");
  assert(Screen::overviewCaption("JIANT FM V10.8.42.fwsc")=="JIANT FM");
  assert(Screen::overviewCaption("chipbox-1.7.0-signatureshowcase.fwsc")=="chipbox");
  assert(Screen::overviewCaption("fm106.fwsc")=="fm106");
  for (int n=0;n<2;++n) {
    widget::Widget::ButtonEvent click{};
    click.pos=screen->overviewPoint(screen->overviewScreen(n).getCenter().x,270);
    click.button=GLFW_MOUSE_BUTTON_LEFT;
    click.action=GLFW_PRESS;
    widget::EventContext clickContext;
    click.context=&clickContext;
    screen->onButton(click);
    assert(!m->slotChooser && m->editorSlot==n);
    SlotBar close;
    close.host=m;
    widget::EventContext closeContext;
    click.context=&closeContext;
    close.onButton(click);
    assert(m->slotChooser);
  }
  context.scene->removeChild(panel);
  delete panel;
  std::cout<<"PASS loaded names, same and different engines, empty slot, engine and preset changes, focus and mute"<<std::endl;
}
