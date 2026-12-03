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
  auto *dial = dynamic_cast<Dial*>(panel->getParam(0));
  assert(dial);
  m->stop=true;
  m->worker.join();
  m->worker=std::thread([]{});
  auto fw=FM1::readBytes(plugin.path+"/Firmwares/Felucca 1.8.3.fwsc");
  assert(m->load("Felucca 1.8.3.fwsc",fw));
  settings::knobMode=settings::KNOB_MODE_LINEAR;
  widget::Widget::DragStartEvent down{};
  down.button=GLFW_MOUSE_BUTTON_LEFT;
  widget::Widget::DragMoveEvent move{};
  move.button=down.button;
  move.mouseDelta={0.f,-44.f};
  widget::Widget::DragEndEvent up{};
  up.button=down.button;

  render("before");
  dial->onDragStart(down);
  dial->onDragMove(move);
  dial->onDragEnd(up);
  assert(m->params[0].getValue()!=0.f);
  assert(m->motionTracks[0].timeline.points.empty());

  dial->onDragStart(down);
  dial->motionPressed -= milliseconds(560); // Test the hold without wall-clock sleeps.
  dial->step();
  assert(dial->takeContext);
  render("record");
  dial->motionStarted -= milliseconds(120);
  dial->onDragMove(move);
  assert(dial->take.points.size()==1);
  dial->motionStarted -= milliseconds(380);
  move.mouseDelta={0.f,36.f};
  dial->onDragMove(move);
  assert(dial->take.points.size()==2);
  dial->motionStarted -= milliseconds(250);
  dial->onDragEnd(up);
  assert(m->playingMotion==1);
  assert(m->motionTracks[0].timeline.points.size()==2);
  assert(m->motionTracks[0].timeline.points[1].ms>=500);
  m->advanceMotion(10000);
  render("playback");
  dial->onDragStart(down);
  dial->onDragEnd(up);
  assert(m->playingMotion==0);
  render("paused");
  dial->onDragStart(down);
  dial->onDragEnd(up);
  assert(m->playingMotion==1);
  ui::Menu menu;
  dial->appendContextMenu(&menu);
  bool cleared=false;
  for (auto *child : menu.children) {
    auto *item=dynamic_cast<ui::MenuItem*>(child);
    if (!item || item->text!="Clear recording") continue;
    widget::Widget::ActionEvent clear{};
    item->onAction(clear);
    cleared=true;
  }
  assert(cleared && m->playingMotion==0 && m->motionTracks[0].timeline.points.empty());
  render("cleared");
  std::cout<<"PASS normal drag, held record with timed pause, release, click pause/resume and panel capture"<<std::endl;
  // Detach this fixture panel before Scene begins destroying its RackWidget.
  context.scene->removeChild(panel);
  delete panel;
}
