#include <patch.hpp>
#include "../src/module.cpp"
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
  m->nativeAudioInput=true; m->ensureSecondSlot()->nativeAudioInput=true;
  assert(m->stereoInputSlots==3);
  render("stereo-input-defaults");
  screen->clickRouting({screen->audioInputCells()+38.f,Screen::audioInputRowY+3.f});
  assert(m->stereoInputSlots==1);
  screen->clickRouting({screen->audioInputCells()+17.f,Screen::audioInputRowY+3.f});
  auto findTrim=[](auto&& self,widget::Widget* w)->StereoInputTrimSlider* {
    if(auto* control=dynamic_cast<StereoInputTrimSlider*>(w)) return control;
    for(auto* child:w->children) if(auto* hit=self(self,child)) return hit;
    return nullptr;
  };
  auto* overlay=context.scene->children.back();
  auto* slider=findTrim(findTrim,overlay);
  assert(slider && slider->trim.slot==0);
  slider->trim.setDisplayValue(25);
  assert(m->stereoInputTrim[0]==.25f && m->stereoInputTrim[1]==1.f);
  context.scene->removeChild(overlay);
  delete overlay;
  render("stereo-input-edited");
  context.scene->removeChild(panel);
  delete panel;
  std::cout<<"PASS compact Routing controls toggle either slot and edit linked per-slot trim"<<std::endl;
}
