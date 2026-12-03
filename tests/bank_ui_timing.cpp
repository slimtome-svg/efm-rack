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
  assert(argc==6);
  load(slot(0),argv[5]);
  load(slot(1),argv[5]);
  m->enterSlot(0);
  m->openSlotChooser();
  render("view");
  Dial* encoder=nullptr;
  for (auto* child : panel->children) {
    if (auto* dial=dynamic_cast<Dial*>(child); dial && dial->index==4)
      encoder=dial;
  }
  assert(encoder);
  assert(encoder->getParamQuantity()->description=="Click for setups");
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
  for (int view=0;view<7;++view) {
    m->enterSlot(view==1 || view==4 || view==6);
    screen->step();
    screen->presetsOpen=view==3;
    screen->infoOpen=view==6;
    screen->controlGroup=view==2 ? Screen::RoutingControls : Screen::SoundControls;
    auto* focused=m->focusedEngine();
    focused->picking=view==4;
    const int navigation=focused->fifth;
    click();
    assert(context.scene->children.size()==childCount+1 && !m->slotChooser);
    assert(!focused->confirm && focused->fifth==navigation);
    overlay=context.scene->children.back();
    context.scene->removeChild(overlay);
    delete overlay;
    encoder->onDragStart(start);
    encoder->onDragMove(turn);
    encoder->onDragEnd(end);
    assert(context.scene->children.size()==childCount && !m->slotChooser);
    focused->picking=false;
  }
  screen->infoOpen=screen->presetsOpen=false;
  std::cout<<"Encoder 5 opens global Setups throughout editor, routing and browsers; drag does not"<<std::endl;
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
  screen->controlGroup=Screen::SoundControls;
  const auto press=[&](float x,int row) {
    event.pos={x,26.f+row*screen->rowH};
    context.scene->mousePos=screen->box.pos.plus(event.pos);
    screen->onButton(event);
  };
  auto& active=slot(0);
  auto& other=slot(1);
  const auto prevMix=m->params[FM1::CROSSFADE].getValue();
  for (auto* engine : {&active,&other}) {
    engine->stop=false;
    engine->worker.join();
    engine->worker=std::thread([engine]{engine->run();});
  }
  for (int id : {0,1,4,5}) m->inputs[id].channels=1;
  for (int id=0;id<4;++id) m->outputs[id].channels=1;
  m->inputs[4].setVoltage(10);
  m->inputs[5].setVoltage(10);
  std::atomic<bool> stopAudio{false};
  std::array<float,2> peaks{};
  std::thread audio([&] {
    constexpr float rate=48000.f;
    constexpr int block=256;
    int frame=0;
    const auto start=steady_clock::now();
    while(!stopAudio) {
      std::this_thread::sleep_until(start+nanoseconds(int64_t(frame)*1000000000/48000));
      for(int n=0;n<block;++n,++frame) {
        m->process({rate,1.f/rate,frame});
        for(int i=0;i<2;++i) peaks[i]=std::max(peaks[i],std::abs(m->outputs[2*i].getVoltage()));
      }
    }
  });
  std::this_thread::sleep_for(milliseconds(800));
  auto millisecondsSince=[](auto started) {
    return std::chrono::duration<double,std::milli>(steady_clock::now()-started).count();
  };
  auto finish=[&](auto started) {
    for(int i=0;i<500;++i) {
      screen->step();
      {
        std::lock_guard<std::mutex> lock(active.guard);
        if(active.userSoundJob==FM1::UserSoundJob::Idle)
          return millisecondsSince(started);
      }
      std::this_thread::sleep_for(milliseconds(10));
    }
    assert(false);
    return -1.;
  };
#ifdef EXPECT_STALE_MENU
  constexpr auto saveLabel = "Save new sound";
#else
  constexpr auto saveLabel = "Save New Sound";
#endif
  auto started=steady_clock::now();
  press(4.f,3);
  assert(screen->controlGroup==Screen::UserSoundControls);
  using Job=FM1::UserSoundJob;
  press(screen->split()+4.f,0);
  std::cout<<"First Save popup created ms "<<millisecondsSince(started)<<std::endl;
  overlay=context.scene->children.back();
  auto* menu=dynamic_cast<ui::Menu*>(overlay->children.front());
  assert(menu);
  ui::TextField* field=nullptr;
  ui::MenuItem* save=nullptr;
  for(auto* item:menu->children) {
    if(auto* text=dynamic_cast<ui::TextField*>(item)) field=text;
    if(auto* action=dynamic_cast<ui::MenuItem*>(item); action && action->text==saveLabel) save=action;
  }
  assert(field && save);
  overlay->box.size={420,380};
  overlay->step(); overlay->step();
  render("save-popup",overlay);
  std::cout<<"First Save popup rendered ms "<<millisecondsSince(started)<<std::endl;
  field->setText("TEST NEW");
  started=steady_clock::now();
  widget::EventContext triggered{};
  widget::Widget::ActionEvent action{};
  action.context=&triggered;
  save->onAction(action);
  std::cout<<"Save action accepted ms "<<millisecondsSince(started)<<std::endl;
  save->onAction(action); // duplicate while pending must leave the first job intact.
  {
    std::lock_guard<std::mutex> lock(active.guard);
    assert(active.userSoundStatus=="Saving…" || active.userSoundStatus=="Saved");
  }
  context.scene->removeChild(overlay);
  delete overlay;
  render("save-feedback");
  std::cout<<"Save feedback rendered ms "<<millisecondsSince(started)<<std::endl;
  std::cout<<"Save ack observed ms "<<finish(started)<<std::endl;
  assert(active.userSounds[0].name=="TEST NEW" && active.userSoundStatus=="Saved to sound library");
  render("bank-saved");
#ifdef EXPECT_STALE_MENU
  press(screen->split()+4.f,0);
  overlay=context.scene->children.back();
  menu=dynamic_cast<ui::Menu*>(overlay->children.front());
  ui::MenuItem* replace=nullptr;
  for(auto* item:menu->children)
    if(auto* entry=dynamic_cast<ui::MenuItem*>(item); entry && entry->text=="TEST NEW") replace=entry;
  assert(replace);
  auto* confirm=replace->createChildMenu();
  assert(confirm && confirm->children.size()==2);
  delete confirm; // Dismiss without pressing Replace.
  assert(active.userSoundJob==Job::Idle && active.userSounds[0].name=="TEST NEW");
  context.scene->removeChild(overlay);
  delete overlay;
#endif
  press(screen->split()+4.f,1);
  overlay=context.scene->children.back();
  menu=dynamic_cast<ui::Menu*>(overlay->children.front());
  ui::MenuItem* loadAction=nullptr;
  for(auto* item:menu->children)
    if(auto* entry=dynamic_cast<ui::MenuItem*>(item); entry && entry->text=="TEST NEW") loadAction=entry;
  assert(loadAction);
  overlay->box.size={420,380};
  overlay->step(); overlay->step();
  render("load-popup",overlay);
  started=steady_clock::now();
  loadAction->onAction(action);
  std::cout<<"Load action ms "<<millisecondsSince(started)<<std::endl;
  context.scene->removeChild(overlay);
  delete overlay;
  std::cout<<"Load ack observed ms "<<finish(started)<<std::endl;
  assert(active.selectedUserSound==0 && active.userSoundStatus=="Loaded");
  auto closeMenu = [&] {
    context.scene->removeChild(overlay);
    delete overlay;
  };
  auto showMenu = [&](int row) {
    press(screen->split()+4.f,row);
    overlay=context.scene->children.back();
    menu=dynamic_cast<ui::Menu*>(overlay->children.front());
    assert(menu);
    overlay->box.size={420,380};
  };
  auto findSound = [&](const std::string& name) -> ui::MenuItem* {
    for (auto* child : menu->children)
      if (auto* item=dynamic_cast<ui::MenuItem*>(child); item && item->text==name) return item;
    return nullptr;
  };
  auto nextMenu = [&](ui::MenuItem* item) {
    assert(item);
    auto* previous=overlay;
    item->onAction(action);
    overlay=context.scene->children.back();
    assert(overlay!=previous);
    context.scene->removeChild(previous);
    delete previous;
    overlay->box.size={420,380};
    menu=dynamic_cast<ui::Menu*>(overlay->children.front());
    overlay->step();
  };
  for (int turn=0;turn<4;++turn) {
    const int from=(turn+1)%2;
    const int to=1-from;
    const auto name="Sound " + std::to_string(turn+1);
    auto& sender=slot(from);
    auto& receiver=slot(to);
    m->enterSlot(from);
    screen->step();
    screen->controlGroup=Screen::UserSoundControls;
    showMenu(0);
    if (auto* saveAs=findSound("Save As")) nextMenu(saveAs);
    for (auto* child : menu->children)
      if (auto* text=dynamic_cast<ui::TextField*>(child)) text->setText(name);
    auto* saveAction=findSound(saveLabel);
    assert(saveAction);
    saveAction->onAction(action);
    closeMenu();
    // Hold the sender guard until the receiving Load has taken its first snapshot.
    {
      std::lock_guard<std::mutex> hold(sender.guard);
      m->enterSlot(to);
      screen->step();
      screen->controlGroup=Screen::UserSoundControls;
      showMenu(1);
      assert(!findSound(name));
      assert(findSound("TEST NEW"));
    }
    started=steady_clock::now();
    while (!findSound(name) && millisecondsSince(started)<2500) {
      screen->step();
      overlay->step();
      std::this_thread::sleep_for(milliseconds(5));
    }
#ifdef EXPECT_STALE_MENU
    assert(!findSound(name));
    std::cout<<"2.1.62 missed "<<name<<" in an already-open menu after the write"<<std::endl;
    closeMenu();
    showMenu(1);
    assert(findSound(name));
#else
    assert(findSound(name));
    std::cout << "Slot " << from << " -> " << to << ' ' << name
              << " appeared in open Load menu after " << millisecondsSince(started) << " ms" << std::endl;
#endif
    int matches=0;
    for (auto* child : menu->children)
      if (auto* item=dynamic_cast<ui::MenuItem*>(child)) {
        assert(item->text.find("  ·  U")==std::string::npos);
        matches += item->text==name;
      }
    assert(matches==1);
    if (!turn) render("load-shared",overlay);
    findSound(name)->onAction(action);
    closeMenu();
    const auto waitStart=steady_clock::now();
    for (;;) {
      {
        std::lock_guard<std::mutex> lock(receiver.guard);
        if (receiver.userSoundJob==Job::Idle) {
          assert(receiver.userSoundStatus=="Loaded");
          assert(receiver.userSounds[receiver.selectedUserSound].name==name);
          break;
        }
      }
      assert(millisecondsSince(waitStart)<2500);
      std::this_thread::sleep_for(milliseconds(5));
    }
  }
#ifndef EXPECT_STALE_MENU
  for (int which=0;which<2;++which) {
    m->enterSlot(which);
    screen->step();
    screen->controlGroup=Screen::UserSoundControls;
    auto& current=slot(which);
    const auto library=[&] { return Screen::readSoundLibrary(current.userSoundFolder(),current.nativeCatalog->fingerprint); };
    showMenu(1);
    auto* recall=findSound("TEST NEW");
    assert(recall && !recall->createChildMenu());
    const auto countBefore=context.scene->children.size();
    const auto before=library();
    auto right=event;
    right.button=GLFW_MOUSE_BUTTON_RIGHT;
    recall->onButton(right);
    assert(context.scene->children.size()==countBefore);
    recall->onAction(action);
    closeMenu();
    const auto settle=[&](const std::string& status) {
      const auto at=steady_clock::now();
      while (true) {
        {
          std::lock_guard<std::mutex> lock(current.guard);
          if (current.userSoundJob==Job::Idle) {
            assert(current.userSoundStatus==status);
            return;
          }
        }
        screen->step();
        assert(millisecondsSince(at)<2500);
        std::this_thread::sleep_for(milliseconds(5));
      }
    };
    settle("Loaded");
    assert(library()==before);
    for (int row : {0,1}) {
      event.button=GLFW_MOUSE_BUTTON_RIGHT;
      const auto children=context.scene->children.size();
      press(screen->split()+4.f,row);
      assert(context.scene->children.size()==children);
      event.button=GLFW_MOUSE_BUTTON_LEFT;
    }
    showMenu(0);
    assert(findSound("Save") && findSound("Save As"));
    overlay->step();
    render("save-associated",overlay);
    nextMenu(findSound("Save"));
    bool question=false;
    for (auto* child : menu->children)
      if (auto* label=dynamic_cast<ui::MenuLabel*>(child)) question |= label->text=="Replace TEST NEW?";
    assert(question && findSound("Replace"));
    render("replace-preset",overlay);
    closeMenu();
    assert(library()==before);
    showMenu(0);
    nextMenu(findSound("Save As"));
    ui::TextField* duplicate=nullptr;
    for (auto* child : menu->children)
      if (auto* text=dynamic_cast<ui::TextField*>(child)) duplicate=text;
    assert(duplicate);
    duplicate->setText("test new");
    findSound(saveLabel)->onAction(action);
    closeMenu();
    settle("Name already exists");
    assert(library()==before);
    showMenu(0);
    nextMenu(findSound("Save"));
    findSound("Replace")->onAction(action);
    closeMenu();
    settle("Saved to sound library");
    assert(library().size()==before.size());
    showMenu(0);
    nextMenu(findSound("Save As"));
    const auto variant=std::string("TTT ") + std::to_string(which+1);
    for (auto* child : menu->children)
      if (auto* text=dynamic_cast<ui::TextField*>(child)) text->setText(variant);
    const auto original=library().at("TEST NEW");
    findSound(saveLabel)->onAction(action);
    closeMenu();
    settle("Saved to sound library");
    assert(library().count(variant)==1 && library().at("TEST NEW")==original);
    current.restorePanelSelection(0,3);
    showMenu(0);
    assert(findSound(saveLabel) && !findSound("Save"));
    closeMenu();
  }
  const auto countBeforeInfo=context.scene->children.size();
  press(screen->split()*.65f,6);
  assert(!screen->infoOpen && context.scene->children.size()==countBeforeInfo);
  press(4.f,6);
  assert(screen->infoOpen);
  screen->infoOpen=false;
  std::cout<<"Verified Save and Save As, cancellation, duplicate guard, factory fallback, recall-only Load, and removed editor Setup hit target"<<std::endl;
#endif
  render("save-load-page");
  m->setupPath=std::string(argv[2])+"/Hayes 1.efmsetup";
  context.scene->mousePos={300,219};
  click();
  overlay=context.scene->children.back();
  menu=dynamic_cast<ui::Menu*>(overlay->children.front());
  assert(findSound("Save") && findSound("Save As…") && findSound("Load…"));
  overlay->box.size={420,380};
  overlay->step();
  render("setup-associated",overlay);
  closeMenu();
  if (std::string(argv[5]).find("Clipper")==0) {
    m->enterSlot(0);
    screen->step();
    screen->controlGroup=Screen::UserSoundControls;
    render("clipper-effects-header");
    assert(screen->effectsInNativeHeader());
    assert(!screen->requestEffects({screen->width()-20.f,4.f}));
    assert(!screen->requestEffects({screen->effectsStart()-2.f,4.f}));
    assert(!screen->requestEffects({screen->effectsStart()+screen->effectsWidth()+3.f,4.f}));
    assert(!screen->requestEffects({screen->effectsStart()+5.f,9.5f}));
    event.pos={screen->effectsStart()+12.f,5.f};
    widget::EventContext effectsEvent{};
    event.context=&effectsEvent;
    screen->onButton(event);
    assert(event.isConsumed());
    std::cout<<"Clipper header Effects hit and adjacent areas verified"<<std::endl;
  }
  stopAudio=true;
  audio.join();
  assert(peaks[0]>.01f && peaks[1]>.01f);
  assert(m->params[FM1::CROSSFADE].getValue()==prevMix);
  assert(other.selectedUserSound==-1);
  std::cout<<"Dual peaks: "<<peaks[0]<<", "<<peaks[1]<<std::endl;
  context.scene->removeChild(panel);
  delete panel;
  return 0;
}
