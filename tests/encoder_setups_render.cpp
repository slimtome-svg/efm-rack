#include <patch.hpp>
#include "../src/module.cpp"
#undef NDEBUG
#include <cassert>
#include <iostream>

struct ManualMidiDriver : midi::Driver {
  midi::InputDevice in;
  midi::OutputDevice out;
  std::string getName() override { return "Core MIDI"; }
  std::vector<int> getInputDeviceIds() override { return {0}; }
  std::vector<int> getOutputDeviceIds() override { return {0}; }
  int getDefaultInputDeviceId() override { return 0; }
  int getDefaultOutputDeviceId() override { return 0; }
  std::string getInputDeviceName(int) override { return "Clipper"; }
  std::string getOutputDeviceName(int) override { return "Clipper"; }
  midi::InputDevice* subscribeInput(int, midi::Input* x) override { in.subscribe(x); return &in; }
  midi::OutputDevice* subscribeOutput(int, midi::Output* x) override { out.subscribe(x); return &out; }
  void unsubscribeInput(int,midi::Input* x) override { in.unsubscribe(x); }
  void unsubscribeOutput(int,midi::Output* x) override { out.unsubscribe(x); }
};
int main(int argc,char** argv) {
  assert(argc==5 || argc==6);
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
  constexpr int scale=4, width=420*scale, height=380*scale;
  glfwSetWindowSize(context.window->win,width,height);
  glfwPollEvents();
  int fbWidth,fbHeight;
  glfwGetFramebufferSize(context.window->win,&fbWidth,&fbHeight);
  assert(fbWidth>=width && fbHeight>=height);
  context.scene = new rack::app::Scene;
  std::cerr<<"Rack scene initialized"<<std::endl;
  Plugin plugin;
  plugin.path=argv[3];
  pluginInstance=&plugin;
  midi::addDriver(4301,new ManualMidiDriver);
  auto* m = new FM1;
  context.engine->addModule(m);
  auto* panel = new FM1Widget(m);
  context.scene->box.size={420,380};
  context.scene->addChild(panel);
  panel->screen->controlGroup=Screen::RoutingControls;
  assert(!m->slotChooser);
  auto* vg=context.window->vg;
  auto render=[&](const std::string& name,widget::Widget* overlay=nullptr) {
    glViewport(0,0,width,height);
    glClear(GL_COLOR_BUFFER_BIT|GL_STENCIL_BUFFER_BIT);
    widget::Widget::DrawArgs args{};
    args.vg=vg;
    args.clipBox={{0,0},{420,380}};
    nvgBeginFrame(vg,420,380,scale);
    panel->draw(args);
    if(overlay) overlay->draw(args);
    nvgEndFrame(vg);
    std::vector<uint8_t> rgb(width*height*3);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadPixels(0,0,width,height,GL_RGB,GL_UNSIGNED_BYTE,rgb.data());
    std::ofstream out(std::string(argv[4])+"/"+name+".ppm",std::ios::binary);
    out<<"P6\n"<<width<<" "<<height<<"\n255\n";
    for(int y=height-1;y>=0;--y) out.write(reinterpret_cast<const char*>(rgb.data()+y*width*3),width*3);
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
  assert(argc==5);
  load(slot(0),"Felucca 1.8.3");
  load(slot(1),"hortator-1.0.1");
  m->enterSlot(0);
  m->openSlotChooser();
  render("view");
  Dial* encoder=nullptr;
  for (auto* child : panel->children) {
    if (auto* dial=dynamic_cast<Dial*>(child); dial && dial->index==4)
      encoder=dial;
  }
  assert(encoder);
  assert(encoder->getParamQuantity()->description=="Dual overview: click for Setups");
  const auto before=m->params[FM1::CROSSFADE].getValue();
  context.scene->mousePos=encoder->box.getCenter();
  widget::EventContext eventContext{};
  widget::Widget::DragStartEvent start{};
  start.context=&eventContext;
  start.button=GLFW_MOUSE_BUTTON_LEFT;
  widget::Widget::DragEndEvent end{};
  end.context=&eventContext;
  end.button=GLFW_MOUSE_BUTTON_LEFT;
  auto click=[&] {
    encoder->onDragStart(start);
    encoder->onDragEnd(end);
  };
  const auto childCount=context.scene->children.size();
  click();
  assert(context.scene->children.size()==childCount+1 && m->slotChooser);
  assert(m->params[FM1::CROSSFADE].getValue()==before);
  auto* overlay=context.scene->children.back();
  overlay->box.size={420,380};
  overlay->step(); overlay->step();
  render("menu",overlay);
  context.scene->removeChild(overlay);
  delete overlay;
  widget::Widget::DragMoveEvent turn{};
  turn.context=&eventContext;
  turn.button=GLFW_MOUSE_BUTTON_LEFT;
  turn.mouseDelta={0.f,-12.f};
  settings::knobMode=settings::KNOB_MODE_LINEAR;
  const float position=m->params[4].getValue();
  encoder->onDragStart(start);
  encoder->onDragMove(turn);
  encoder->onDragEnd(end);
  assert(context.scene->children.size()==childCount && m->slotChooser);
  assert(m->params[4].getValue()!=position);
  settings::knobMode=settings::KNOB_MODE_ROTARY_RELATIVE;
  turn.mouseDelta={.1f,0.f};
  encoder->onDragStart(start);
  encoder->onDragMove(turn);
  encoder->onDragEnd(end);
  assert(context.scene->children.size()==childCount && m->slotChooser);
  m->enterSlot(1);
  slot(1).picking=true;
  click();
  assert(slot(1).confirm && !slot(0).confirm && !m->slotChooser);
  assert(context.scene->children.size()==childCount);
  slot(1).picking=false;
  const int navigation=slot(1).fifth;
  click();
  assert(slot(1).fifth==(navigation+1)%3 && !m->slotChooser);
  encoder->onDragStart(start);
  encoder->selectPressed-=milliseconds(650);
  encoder->onDragEnd(end);
  assert(m->slotChooser && context.scene->children.size()==childCount);
  widget::Widget::ButtonEvent event{};
  event.context=&eventContext;
  event.button=GLFW_MOUSE_BUTTON_LEFT;
  event.action=GLFW_PRESS;
  for(int slotIndex=0;slotIndex<2;++slotIndex) {
    m->openSlotChooser();
    event.pos=screen->overviewPoint(slotIndex?1020.f:220.f,180.f);
    screen->onButton(event);
    assert(!m->slotChooser && m->editorSlot==slotIndex);
  }
  m->enterSlot(0);
  screen->step();
  screen->controlGroup=Screen::SystemControls;
  const auto assertControl=[&](int row,int key) {
    event.pos={screen->split()+3.f,26.f+row*screen->rowH};
    slot(0).panelKeys=0;
    screen->onButton(event);
    assert(slot(0).panelKeys==(1u<<key));
  };
  assertControl(2,9);
  assertControl(3,1);
  fm_key(slot(0).core,9,true); boot(slot(0),4300);
  fm_key(slot(0).core,9,false); boot(slot(0),4300);
  render("local-save");
  std::cout<<"PASS overview knob click, drag suppression, focused editor confirm and navigation, hold, and display click\n";
  context.scene->removeChild(panel);
  delete panel;
  return 0;
}
