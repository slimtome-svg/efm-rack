#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main(int argc,char **argv) {
  assert(argc==2);
  rack::Context context;
  rack::contextSet(&context);
  FM1 m;
  m.stop=true;
  m.worker.join();
  m.worker=std::thread([] {});
  assert(m.load("April OS Beta 1.1", FM1::readBytes(argv[1])));
  Screen screen;
  screen.m=&m;
  auto run=[&](int slices) {
    const int16_t *audio;
    while (slices--) assert(fm_step(m.core,&audio)>=0);
  };
  auto click=[&](float x,float y,int button=GLFW_MOUSE_BUTTON_LEFT) {
    widget::EventContext ctx;
    Screen::ButtonEvent event{};
    event.context=&ctx;
    event.button=button;
    event.action=GLFW_PRESS;
    event.pos={screen.width()+x*screen.box.size.y/240.f,y*screen.box.size.y/240.f};
    screen.onButton(event);
    return ctx.consumed;
  };
  auto refresh=[&]{
    screen.paintedGeneration=m.generation;
    screen.paintedAprilHome=fm_april_home_view(m.core);
  };
  run(68000);
  for(float height:{121.f,175.f}) {
    screen.box.size={height*287/121,height};
    refresh();
    assert(screen.paintedAprilHome==0);
    assert(!click(120,32) && !click(175,21) && !click(175,46));
    assert(!click(175,32,GLFW_MOUSE_BUTTON_RIGHT));
    assert(click(60,32)); // Current tab.
    assert(click(175,32));
    run(7000);
    std::cout<<"Track tab native view "<<fm_april_home_view(m.core)<<std::endl;
    assert(fm_april_home_view(m.core)==1);
    assert(!click(60,32)); // Stale painted firmware state.
    refresh();
    assert(click(60,32));
    run(7000);
    assert(fm_april_home_view(m.core)==0);
  }
  fm_key(m.core,4,true);
  run(256);
  fm_key(m.core,4,false);
  run(7500);
  refresh();
  assert(screen.paintedAprilHome==-1 && !click(175,32));
  std::cout<<"PASS April SAMPLE and TRACKS round trip at two UI scales, current tab, stale layout, other page and off-target clicks\n";
}
