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
  for(int row=0;row<modulation::routeCount;++row) {
    assert(m->modulationRoute(row).target==modulation::Off);
    assert(Screen::routeAmountLabel(m->modulationRoute(row))=="100%");
  }
  render("routing-defaults");
  for(auto [row, target, depth, note]:std::array<std::array<int,4>,5>{{
      {0,modulation::Off,-25,60},
      {1,modulation::PitchA,100,60},
      {2,modulation::LevelA,0,60},
      {3,modulation::PanB,45,60},
      {4,modulation::NoteB,-10,72}}}) {
    m->setModulationRoute(row,{0,target,depth,note,-1});
  }
  auto* saved=m->dataToJson();
  m->dataFromJson(saved);
  json_decref(saved);
  const char* labels[]={"-25%","100%","0%","+45%","Note 72"};
  for(int row=0;row<5;++row) assert(Screen::routeAmountLabel(m->modulationRoute(row))==labels[row]);
  render("routing-edited");
  auto findSlider=[](auto&& self,widget::Widget* root) -> ModulationSlider* {
    if(auto* slider=dynamic_cast<ModulationSlider*>(root)) return slider;
    for(auto* child:root->children) if(auto* slider=self(self,child)) return slider;
    return nullptr;
  };
  for(int row:{0,4}) {
    auto* screen=panel->screen;
    screen->clickRouting({screen->routingDivider()*.8f,Screen::firstRouteY+Screen::visibleRouteRowH*(row+.5f)});
    auto* menu=context.scene->children.back();
    auto* slider=findSlider(findSlider,menu);
    assert(slider && slider->control.index==row && slider->control.note==(row==4));
    assert(slider->control.getValue()==(row==4?72:-25));
    context.scene->removeChild(menu);
    delete menu;
  }
  context.scene->removeChild(panel);
  delete panel;
  std::cout<<"PASS all 16 defaults, signed amounts, zero, notes, JSON reload, and click editors"<<std::endl;
}
