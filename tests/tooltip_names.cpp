#include <patch.hpp>
#include "../src/module.cpp"
#undef NDEBUG
#include <cassert>
#include <iostream>

int main(int argc,char** argv) {
  assert(argc==6);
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
  auto& second=*m->ensureSecondSlot();
  assert(m->load("Clipper 1.3.1",FM1::readBytes(plugin.path+"/Firmwares/Clipper 1.3.1.fwsc")));
  assert(second.load("Felucca 1.8.3",FM1::readBytes(plugin.path+"/Firmwares/Felucca 1.8.3.fwsc")));
  m->openSlotChooser();
  context.scene->box.size={420,380};
  context.scene->addChild(panel);
  const bool old = settings::tooltips;
  settings::tooltips = true;
  auto render = [&](const std::string& name, widget::Widget& widget, ui::Tooltip* tooltip=nullptr) {
    auto* vg = context.window->vg;
    glViewport(0,0,420,380);
    glClear(GL_COLOR_BUFFER_BIT|GL_STENCIL_BUFFER_BIT);
    widget::Widget::DrawArgs args{};
    args.vg=vg;
    args.clipBox={{0,0},{420,380}};
    nvgBeginFrame(vg,420,380,1);
    widget.draw(args);
    if(tooltip) {
      nvgSave(vg);
      nvgTranslate(vg,tooltip->box.pos.x,tooltip->box.pos.y);
      tooltip->draw(args);
      nvgRestore(vg);
    }
    nvgEndFrame(vg);
    std::array<uint8_t,420*380*3> rgb;
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadPixels(0,0,420,380,GL_RGB,GL_UNSIGNED_BYTE,rgb.data());
    std::ofstream png(std::string(argv[4])+"/"+name+".ppm",std::ios::binary);
    png<<"P6\n420 380\n255\n";
    for(int y=379;y>=0;--y) png.write(reinterpret_cast<const char*>(rgb.data()+y*420*3),420*3);
    assert(png.good());
  };
  {
    Face previous;
    previous.box.size={420,380};
    previous.art=context.window->loadImage(argv[5]);
    assert(previous.art);
    render("before",previous);
  }
  render("after",*panel);
  auto verify = [&](auto& widget, const std::string& expected) {
    widget::Widget::EnterEvent enter;
    widget::Widget::LeaveEvent leave;
    const auto count = APP->scene->children.size();
    widget.onEnter(enter);
    auto* tooltip=dynamic_cast<ui::Tooltip*>(APP->scene->children.back());
    assert(tooltip && tooltip->text == expected);
    if(expected=="Home" || expected.rfind("Button ",0)==0) {
      tooltip->step();
      render(expected,*panel,tooltip);
    }
    std::cout << tooltip->text << '\n';
    widget.onEnter(enter);
    assert(APP->scene->children.size()==count+1);
    widget.onLeave(leave);
    assert(APP->scene->children.size()==count);
    settings::tooltips=false;
    widget.onEnter(enter);
    assert(APP->scene->children.size()==count);
    settings::tooltips=true;
  };

  std::array<Dial*,5> encoders{};
  for (auto* child : panel->children)
    if (auto* dial=dynamic_cast<Dial*>(child)) encoders[dial->index]=dial;
  assert(std::all_of(encoders.begin(),encoders.end(),[](auto* dial) { return dial; }));
  for (int view=0;view<3;++view) {
    if (view==0) m->openSlotChooser();
    else m->enterSlot(view-1);
    panel->screen->step();
    for (int index=0;index<4;++index) {
      const size_t count=APP->scene->children.size();
      widget::Widget::EnterEvent enter;
      widget::Widget::HoverEvent motion;
      widget::EventContext hoverContext{};
      motion.context=&hoverContext;
      widget::Widget::LeaveEvent leave;
      encoders[index]->onEnter(enter);
      encoders[index]->onHover(motion);
      assert(APP->scene->children.size()==count);
      encoders[index]->onLeave(leave);
      render("encoder-"+std::to_string(index+1)+"-view-"+std::to_string(view),*panel);
    }
    verify(*encoders[4],"Click for setups");
    widget::Widget::EnterEvent enter;
    widget::Widget::LeaveEvent leave;
    encoders[4]->onEnter(enter);
    auto* tooltip=dynamic_cast<ui::Tooltip*>(APP->scene->children.back());
    assert(tooltip);
    tooltip->step();
    render("encoder-5-view-"+std::to_string(view),*panel,tooltip);
    encoders[4]->onLeave(leave);
  }
  m->openSlotChooser();
  unsigned namedPorts=0, buttonCount=0, midiCount=0;
  for(auto* child:panel->children) {
    if(auto* port=dynamic_cast<NamedPort*>(child)) {
      const std::string expected=port->type==engine::Port::OUTPUT ? "Audio output "+std::to_string(port->portId+1)
          : port->portId==FM1::AUDIO ? "Stereo input" : "Modulation input "+std::to_string(port->portId+1);
      verify(*port,expected);
      ++namedPorts;
    } else if(auto* zone=dynamic_cast<Zone*>(child)) {
      if(zone->name=="Button A") { verify(*zone,"Button A"); ++buttonCount; }
      else if(zone->name=="MIDI In") { verify(*zone,"MIDI In"); ++midiCount; }
      else if(zone->name=="MIDI Out") { verify(*zone,"MIDI Out"); ++midiCount; }
    } else if(auto* button=dynamic_cast<Push*>(child)) {
      int i=button->paramId-FM1::BUTTON;
      verify(*button,i ? std::string("Button ")+char('A'+i-1) : "Home");
      ++buttonCount;
    }
  }
  assert(namedPorts==17 && buttonCount==5 && midiCount==2);
  assert(m->inputInfos[FM1::CLOCK]->getName()=="MIDI clock pulse (24 PPQN)");
  assert(m->inputInfos[FM1::RESET]->getName()=="MIDI restart");
  settings::tooltips=old;
  context.scene->removeChild(panel);
  delete panel;
  std::cout << "PASS exact Rack tooltip text and hover lifecycle\n";
}
