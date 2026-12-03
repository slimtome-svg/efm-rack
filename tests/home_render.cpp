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
  for (int i=0;i<2;++i) {
    auto& e=slot(i);
    e.stop=true; e.worker.join(); e.worker=std::thread([]{});
  }
  load(slot(0),"Clipper 1.3.1");
  load(slot(1),"Nebula 0.5");
  m->enterSlot(1);
  m->openSlotChooser();
  m->secondSlot.load()->midiInput.physicalFM1=true;
  m->secondSlot.load()->clipperProfile=FM1::ClipperHybridHome;
  midi::InputDevice device;
  device.subscribe(&m->secondSlot.load()->midiInput);
  int frame=0;
  auto tick=[&] { m->process({48000,1.f/48000,frame++}); };
  auto cc=[&](uint8_t id,uint8_t value) {
    midi::Message message;
    message.bytes={0xb0,id,value};
    message.frame=frame;
    device.onMessage(message);
    tick();
  };
  tick();
  render("encoder-before");
  m->enterSlot(0);
  render("editor-home");
  m->enterSlot(1);
  m->openSlotChooser();
  for (const auto [id,delta]:std::array<std::pair<uint8_t,int>,4>{{{74,12},{71,-12},{16,18},{17,-18}}}) {
    cc(id,64);
    cc(id,64+delta);
  }
  render("encoder-after");
  assert(m->params[0].getValue()==12.f && m->params[1].getValue()==-12.f);
  assert(m->params[2].getValue()==18.f && m->params[3].getValue()==-18.f);
  assert(m->slotChooser);
  context.scene->removeChild(panel);
  delete panel;
  std::cout<<"PASS rendered all four visible indicators, both directions, in dual overview"<<std::endl;
}
