#include "../src/module.cpp"
#include <OpenGL/OpenGL.h>
#include <cassert>
#include <fstream>
#include <iostream>

int main(int argc,char** argv) {
  assert(argc==5);
  constexpr int width=1826,height=1646;
  CGLPixelFormatAttribute attributes[]={kCGLPFAColorSize,CGLPixelFormatAttribute(32),
      kCGLPFAAlphaSize,CGLPixelFormatAttribute(8),CGLPixelFormatAttribute(0)};
  CGLPixelFormatObj format=nullptr;
  GLint count=0;
  auto status=CGLChoosePixelFormat(attributes,&format,&count);
  assert(status==kCGLNoError && count>0);
  CGLContextObj gl=nullptr;
  assert(CGLCreateContext(format,nullptr,&gl)==kCGLNoError);
  CGLDestroyPixelFormat(format);
  assert(CGLSetCurrentContext(gl)==kCGLNoError);
  assert(glewInit()==GLEW_OK);
  GLuint frame,color,stencil;
  glGenFramebuffers(1,&frame); glBindFramebuffer(GL_FRAMEBUFFER,frame);
  glGenRenderbuffers(1,&color); glBindRenderbuffer(GL_RENDERBUFFER,color);
  glRenderbufferStorage(GL_RENDERBUFFER,GL_RGBA8,width,height);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_RENDERBUFFER,color);
  glGenRenderbuffers(1,&stencil); glBindRenderbuffer(GL_RENDERBUFFER,stencil);
  glRenderbufferStorage(GL_RENDERBUFFER,GL_STENCIL_INDEX8,width,height);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_STENCIL_ATTACHMENT,GL_RENDERBUFFER,stencil);
  assert(glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE);
  glViewport(0,0,width,height);
  glClear(GL_COLOR_BUFFER_BIT|GL_STENCIL_BUFFER_BIT);
  NVGcontext* vg=nvgCreateGL2(NVG_ANTIALIAS|NVG_STENCIL_STROKES);
  assert(vg);
  rack::Context context; rack::contextSet(&context);
  Plugin plugin; plugin.path=argv[1]; pluginInstance=&plugin;
  {
    FM1 host;
    auto* second=host.ensureSecondSlot();
    for(auto* slot:{&host,second}) {
      slot->stop=true; slot->worker.join(); slot->worker=std::thread([]{});
      const auto filename=std::string(argv[1])+"/Firmwares/"+(slot==&host?"Felucca 1.8.3.fwsc":"FMini-1 2.6.0.fwsc");
      assert(slot->load(system::getStem(filename),FM1::readBytes(filename)));
      for(int steps=0;steps<70000;++steps) {
        const int16_t* pcm;
        assert(fm_step(slot->core,&pcm)>=0);
      }
      fm_lcd(slot->core,slot->lcd.data());
      slot->meterVoltage=slot==&host?.5f:.7f;
    }
    host.params[FM1::mixParam(0, FM1::LEVEL)].setValue(1);
    host.params[FM1::mixParam(1, FM1::LEVEL)].setValue(1.08);
    host.params[FM1::mixParam(0, FM1::PAN)].setValue(-.46);
    host.params[FM1::mixParam(1, FM1::PAN)].setValue(.46);
    assert(nvgCreateFont(vg,"rack-test",argv[4])>=0);
    host.openSlotChooser();
    Screen screen; screen.m=screen.slotHost=&host;
#ifdef OLD_PANEL
    const auto screenPos=FM1Widget::point(103,100);
    screen.box.size={FM1Widget::point(932,393).x,119};
#else
    const auto screenPos=FM1Widget::point(145,145);
    screen.box.size=FM1Widget::point(1278,535);
#endif
    Face face; face.box.size={420,380}; face.art=std::make_shared<window::Image>();
    face.art->loadFile(argv[2],vg);
    assert(face.art->handle>0);
    SlotBar close; close.host=&host;
#ifdef OLD_PANEL
    close.box.size={118,11};
    const Vec closePos={screenPos.x+(screen.box.size.x-close.box.size.x)/2,151};
#else
    close.box.size={28,10};
    const Vec closePos={screenPos.x+5,screenPos.y+screen.box.size.y-13};
#endif
    widget::Widget::DrawArgs draw{};
    draw.vg=vg;
    auto render=[&](const std::string& state) {
      glClear(GL_COLOR_BUFFER_BIT|GL_STENCIL_BUFFER_BIT);
      nvgBeginFrame(vg,width,height,1);
      nvgScale(vg,width/420.f,height/380.f);
      face.draw(draw);
      auto layer=[&](widget::Widget& widget,Vec p) {
        nvgSave(vg);
        nvgTranslate(vg,p.x,p.y);
        widget.draw(draw);
        nvgRestore(vg);
      };
      layer(screen,screenPos);
      layer(close,closePos);
#ifdef OLD_PANEL
      for(int x:{173,423,674,927,1179}) {
        Dial dial;
        layer(dial,FM1Widget::point(x,628).minus(dial.box.size.div(2)));
      }
      for(int row=0;row<2;++row) for(int col=0;col<4;++col) {
        InputModeLabel input; input.host=&host; input.jack=4*row+col; input.box.size={31,10};
        OutputModeLabel output; output.host=&host; output.jack=2*col+row; output.box.size={29,10};
        const int ix[]={82,196,311,427}, ox[]={912,1025,1137,1249};
        layer(input,FM1Widget::point(ix[col],row?1028:872).minus({15.5f,23}));
        layer(output,FM1Widget::point(ox[col],row?1028:872).minus({14.5f,23}));
      }
#else
      for(int x:{235,581,933,1282,1628}) {
        Dial dial;
        layer(dial,FM1Widget::point(x,871).minus(dial.box.size.div(2)));
      }
#endif
      nvgEndFrame(vg);
      std::vector<uint8_t> pixels(width*height*3);
      glPixelStorei(GL_PACK_ALIGNMENT,1);
      glReadPixels(0,0,width,height,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
      std::ofstream out(std::string(argv[3])+"/"+state+".ppm",std::ios::binary);
      out<<"P6\n"<<width<<' '<<height<<"\n255\n";
      for(int y=height-1;y>=0;--y)
        out.write(reinterpret_cast<const char*>(pixels.data()+y*width*3),width*3);
      assert(out.good());
    };
#ifdef OLD_PANEL
    render("2.1.40-overview");
#else
    render("2.1.41-overview");
    auto click=[&](auto& target,Vec at={}) {
      widget::EventContext event;
      widget::Widget::ButtonEvent press{};
      press.context=&event;
      press.pos=at; press.button=GLFW_MOUSE_BUTTON_LEFT; press.action=GLFW_PRESS;
      target.onButton(press);
      assert(event.consumed);
    };
    for(int slot:{0,1}) {
      const auto center=screen.overviewScreen(slot).getCenter();
      click(screen,screen.overviewPoint(center.x,center.y));
      assert(!host.slotChooser && host.editorSlot==slot);
      screen.step();
      assert(screen.m==(slot?second:&host));
      render(slot?"2.1.41-editor-b":"2.1.41-editor-a");
      click(close);
      assert(host.slotChooser);
      screen.step();
    }
#endif
  }
  nvgDeleteGL2(vg);
  CGLDestroyContext(gl);
  std::cout<<"Rendered Rack SDK NanoVG overview"<<std::endl;
}
