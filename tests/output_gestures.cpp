#include <patch.hpp>
#include "../src/module.cpp"
#undef NDEBUG
#include <cassert>
#include <iostream>

int main(int argc,char** argv) {
  assert(argc==5);
  rack::Context context;
  rack::contextSet(&context);
  rack::random::init();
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
  init(&plugin);
  auto* m = new FM1;
  m->model = modelFM1;
  context.engine->addModule(m);
  auto* panel = new FM1Widget(m);
  context.scene->box.size={420,380};
  context.scene->addChild(panel);
  panel->screen->controlGroup=Screen::RoutingControls;
  assert(!m->slotChooser);
  auto* vg=context.window->vg;
  auto render=[&](const std::string& name,widget::Widget* overlay=nullptr,int scale=1) {
    const int width=420*scale, height=380*scale;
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
    out<<"P6\n"<<width<<' '<<height<<"\n255\n";
    for(int y=height-1;y>=0;--y) out.write(reinterpret_cast<const char*>(rgb.data()+y*width*3),width*3);
    assert(out.good());
  };
  auto& evt=*context.event;
  evt.rootWidget=context.scene;
  auto* rack=context.scene->rack;
  auto* screen=panel->screen;
  std::array<OutputJack*,8> outs{};
  std::array<app::PortWidget*,8> ins{};
  for(auto* control:panel->children) {
    if(auto* o=dynamic_cast<OutputJack*>(control)) outs[o->portId]=o;
    else if(auto* i=dynamic_cast<app::PortWidget*>(control))
      if(i->type==engine::Port::INPUT && i->portId<8) ins[i->portId]=i;
  }
  const auto at=[](widget::Widget* w) {return w->getAbsoluteOffset(w->box.size.div(2));};
  const auto button=[&](widget::Widget* w,int kind,int edge,int mods=0) {
    evt.handleButton(at(w),kind,edge,mods);
  };
  const auto click=[&](widget::Widget* w,int kind=GLFW_MOUSE_BUTTON_LEFT) {
    button(w,kind,GLFW_PRESS); button(w,kind,GLFW_RELEASE);
  };
  const auto drag=[&](widget::Widget* from, widget::Widget* to) {
    button(from,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS);
    evt.handleHover(at(to),at(to).minus(at(from)));
    button(to,GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE);
  };
  bool popupRendered[2]{};
  auto chooseMode=[&](int jack,bool mono) {
    auto* output=outs[jack];
    context.scene->mousePos={416,377};
    const auto count=context.scene->children.size();
    const bool before=m->outputIsMono(jack);
    const auto cableCount=rack->getCables().size();
    button(output,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS);
    assert(m->outputIsMono(jack)==before && rack->getCables().size()==cableCount);
    button(output,GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE);
    assert(m->outputIsMono(jack)==before && context.scene->children.size()==count+1);
    auto* overlay=context.scene->children.back();
    auto findMenu=[](auto&& self,widget::Widget* root)->ui::Menu* {
      if(auto* menu=dynamic_cast<ui::Menu*>(root)) return menu;
      for(auto* c:root->children) if(auto* menu=self(self,c)) return menu;
      return nullptr;
    };
    auto* menu=findMenu(findMenu,overlay);
    assert(menu);
    OutputPairModeItem *choice=nullptr;
    std::vector<StereoPanSlider*> pans;
    for(auto* child:menu->children) {
      if(auto* item=dynamic_cast<OutputPairModeItem*>(child); item && item->mono==mono) choice=item;
      if(auto* pan=dynamic_cast<StereoPanSlider*>(child)) pans.push_back(pan);
    }
    assert(choice && choice->jack==(jack&~1) && pans.size()==2);
    assert(pans[0]->visible==!before && pans[1]->visible==!before);
    assert(pans[0]->pan.input==(jack&~1) && pans[1]->pan.input==(jack|1));
    assert(pans[0]->pan.getDefaultValue()==-1 && pans[1]->pan.getDefaultValue()==1);
    choice->doAction();
    assert(m->outputIsMono(jack)==mono && m->outputIsMono(jack^1)==mono);
    assert(pans[0]->visible==!mono && pans[1]->visible==!mono);
    assert(!overlay->requestedDelete);
    if(!popupRendered[mono]) {
      overlay->box.size={420,380};
      menu->box.pos={416,377};
      overlay->step();
      overlay->step();
      const auto menuEnd=menu->box.getBottomRight();
      assert(menu->box.pos.x>=0 && menu->box.pos.y>=0 && menuEnd.x<=420 && menuEnd.y<=380);
      float bottom=0;
      for (auto* child:menu->children) {
        if (!child->visible) continue;
        assert(child->box.pos.y>=bottom && child->box.getBottomRight().y<=menu->box.size.y);
        bottom=child->box.getBottomRight().y;
      }
      if (mono) {
        render("dual-mono-popup",overlay,2);
      } else {
        assert(pans[0]->box.size.x>=148 && pans[1]->box.size.x>=148);
        assert(pans[0]->pan.getLabel()=="L pan" && pans[1]->pan.getLabel()=="R pan");
        pans[0]->pan.reset();
        pans[1]->pan.reset();
        assert(pans[0]->pan.getDisplayValueString()=="100% L");
        assert(pans[1]->pan.getDisplayValueString()=="100% R");
        render("stereo-hard-left-right-popup",overlay,2);
        pans[0]->pan.setValue(0.f);
        pans[1]->pan.setValue(0.f);
        assert(pans[0]->pan.getDisplayValueString()=="Center");
        assert(pans[1]->pan.getDisplayValueString()=="Center");
        render("stereo-centered-popup",overlay,2);
        for(int ch=0;ch<2;++ch) {
          widget::EventContext moveContext;
          widget::Widget::DragMoveEvent move{};
          move.context=&moveContext;
          move.mouseDelta={ch ? -25.f : 25.f,0.f};
          pans[ch]->onDragMove(move);
          assert(ch ? pans[ch]->pan.getValue()<0.f : pans[ch]->pan.getValue()>0.f);
          assert(std::abs(pans[ch]->pan.getValue())<1.f);
        }
        pans[0]->pan.setValue(1.f);
        pans[1]->pan.setValue(-1.f);
        render("stereo-reversed-popup",overlay,2);
        pans[0]->pan.reset();
        pans[1]->pan.reset();
      }
      popupRendered[mono]=true;
    }
    context.scene->removeChild(overlay);
    delete overlay;
  };
  for(int jack=0;jack<8;++jack) {
    assert(outs[jack] && ins[jack]);
    chooseMode(jack,true);
    chooseMode(jack,false);
  }
  auto verifyMenu=[&](OutputJack* out) {
    const auto count=context.scene->children.size();
    click(out,GLFW_MOUSE_BUTTON_RIGHT);
    assert(context.scene->children.size()==count+1);
    auto* menu=context.scene->children.back();
    unsigned commands=0;
    auto inspect=[](auto&& self,widget::Widget* w,unsigned& hits)->void {
      if(auto* item=dynamic_cast<ui::MenuItem*>(w))
        if(std::string(typeid(*item).name()).find("Port")!=std::string::npos) ++hits;
      for(auto* c:w->children) self(self,c,hits);
    };
    inspect(inspect,menu,commands);
    assert(commands>=2);
    evt.finalizeWidget(menu);
    context.scene->removeChild(menu);
    delete menu;
  };
  verifyMenu(outs[0]);
  drag(outs[0],ins[0]);
  auto* cable=rack->getCable(outs[0],ins[0]);
  assert(cable && cable->isComplete() && !m->outputIsMono(0));
  verifyMenu(outs[0]);
  chooseMode(0,true);
  assert(m->outputIsMono(0) && rack->getCable(outs[0],ins[0])==cable);
  auto color=cable->color;
  drag(outs[0],outs[2]);
  cable=rack->getCable(outs[2],ins[0]);
  assert(cable && color::isEqual(cable->color,color) && !m->outputIsMono(2) && m->outputIsMono(0));
  drag(ins[1],outs[2]);
  assert(rack->getCompleteCablesOnPort(outs[2]).size()==2);
  assert(!m->outputIsMono(2));
  click(outs[2],GLFW_MOUSE_BUTTON_RIGHT);
  auto* cloneMenu=context.scene->children.back();
  auto findCommand=[](auto&& self,widget::Widget* w,const char* kind)->widget::Widget* {
    if(std::string(typeid(*w).name()).find(kind)!=std::string::npos) return w;
    for(auto* child:w->children) if(auto* hit=self(self,child,kind)) return hit;
    return nullptr;
  };
  auto* clone=findCommand(findCommand,cloneMenu,"PortCloneCableItem");
  assert(clone);
  auto* top=rack->getTopCable(outs[2]);
  auto* sourceIn=top->inputPort;
  auto cloneColor=top->color;
  widget::EventContext command;
  widget::Widget::ButtonEvent selectClone;
  selectClone.context=&command;
  selectClone.button=GLFW_MOUSE_BUTTON_LEFT;
  selectClone.action=GLFW_PRESS;
  clone->onButton(selectClone);
  assert(command.target==outs[2]);
  // Finish Rack's deferred overlay close before simulating the next mouse move.
  if(cloneMenu->parent) {
    context.scene->removeChild(cloneMenu);
    delete cloneMenu;
  }
  evt.setDraggedWidget(command.target,GLFW_MOUSE_BUTTON_LEFT);
  assert(rack->getIncompleteCables().size()==1);
  evt.handleHover(at(outs[3]),at(outs[3]).minus(at(outs[2])));
  button(outs[3],GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE);
  auto* duplicate=rack->getCable(outs[3],sourceIn);
  assert(duplicate && color::isEqual(duplicate->color,cloneColor) && !m->outputIsMono(3));
  button(outs[2],GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,GLFW_MOD_SHIFT);
  button(outs[2],GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE,GLFW_MOD_SHIFT);
  assert(rack->getCompleteCablesOnPort(outs[2]).size()==1);
  rack->clearCables();
  assert(!m->outputIsMono(2));
  auto rows=screen->outputRows();
  assert(rows.count==5 && rows.rows[0].mono && rows.rows[1].mono && !rows.rows[2].mono);
  m->monoRoutes[0]=2;
  auto* b=m->ensureSecondSlot();
  b->monoRoutes[1]=1;
  const float x=screen->routingCells()+4;
  screen->clickRouting({x,Screen::firstOutputY+screen->outputRowHeight(rows.count)*1.5f});
  assert(m->monoRoutes[0]==2 && m->monoRoutes[1]==0 && b->monoRoutes[1]==1);
  auto* state=m->dataToJson();
  m->dataFromJson(state);
  json_decref(state);
  assert(m->monoOutputPairs==1 && m->monoRoutes[0]==2 && m->monoRoutes[1]==0 && b->monoRoutes[1]==1);
  render("mixed-outputs");
  for(int pair=1;pair<4;++pair) chooseMode(2*pair,true);
  assert(screen->outputRows().count==8);
  render("mono-outputs");
  for(int pair=0;pair<4;++pair) chooseMode(2*pair+1,false);
  assert(screen->outputRows().count==4);
  render("stereo-outputs");
  for(int pair=0;pair<4;++pair) evt.finalizeWidget(outs[2*pair]);
  context.scene->removeChild(panel);
  delete panel;
  std::cout<<"PASS real Rack clicks, both jacks of all pairs, verified native menus, creation, moving, stacking, duplication, removal, colors, mixed and all-mode matrix, JSON reload"<<std::endl;
}
