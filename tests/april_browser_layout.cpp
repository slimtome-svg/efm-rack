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
  assert(m.load("April OS Beta 1.1",FM1::readBytes(argv[1])));
  Screen screen;
  screen.m=&m;
  screen.step();
  screen.presetsOpen=true;
  for(float height:{121.f,175.f}) {
    screen.box.size={height*287/121,height};
    const float boundary=screen.split();
    assert(boundary>screen.width()*.45f && boundary<screen.width()*.5f);
    assert(screen.native->groups.size()==5);
    for(int group=0;group<5;++group) {
      const auto &items=screen.native->groups[group].items;
      assert(items.size()==(group==0?4:8));
      screen.clickList({boundary-1,27.f+11.f*group});
      assert(screen.category==group && !m.experimentalSelection.type);
      for(std::size_t row=0;row<items.size();++row) {
        if (int(row)>=screen.rows()) { screen.presetOffset=screen.rows(); }
        const auto y=27.f+11.f*(int(row)-screen.presetOffset);
        screen.clickList({boundary+1,y});
        assert(m.experimentalSelection.type==items[row].action);
        assert(m.experimentalSelection.id==items[row].id);
        m.experimentalSelection={};
      }
    }
  }
  std::cout<<"PASS all April sample group and project click targets on both sides of the widened divider at two sizes\n";
}
