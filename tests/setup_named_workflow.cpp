#include "../src/module.cpp"
#undef NDEBUG
#include <cassert>
#include <iostream>

std::string chosen, suggested, question;
bool confirm = false;
extern "C" char* osdialog_file(osdialog_file_action, const char*, const char* name, osdialog_filters*) {
  suggested = name ? name : "";
  return chosen.empty() ? nullptr : strdup(chosen.c_str());
}
extern "C" int osdialog_message(osdialog_message_level, osdialog_message_buttons, const char* message) {
  question = message;
  return confirm;
}
int main(int argc,char** argv) {
  assert(argc==2);
  Context context;
  contextSet(&context);
  const std::string dir=argv[1];
  const auto one=dir+"/Hayes 1.efmsetup", two=dir+"/Hayes 2.efmsetup";
  FM1 a,b;
  assert(a.setupName().empty() && b.setupName().empty());
  a.chooseSetup(true);
  assert(a.setupName().empty() && suggested=="My Setup.efmsetup");
  chosen=dir+"/Hayes 1";
  a.params[FM1::CROSSFADE].setValue(.3f);
  a.chooseSetup(true);
  assert(a.setupPath==one && a.setupName()=="Hayes 1" && b.setupName().empty());
  a.params[FM1::CROSSFADE].setValue(.7f);
  a.chooseSetup(true);
  assert(question=="Replace Hayes 1?" && a.setupPath==one);
  assert(b.loadSetup(one) && b.params[FM1::CROSSFADE].getValue()==.3f);
  confirm=true;
  a.chooseSetup(true);
  assert(a.setupPath==one && b.loadSetup(one) && b.params[FM1::CROSSFADE].getValue()==.7f);
  a.params[FM1::CROSSFADE].setValue(.55f);
  a.setModulationRoute(0,{1,modulation::LevelB,-61,60,-1});
  chosen.clear(); // The native chooser reports Cancel by returning no path.
  question.clear();
  confirm=false;
  a.chooseSetup(true,true);
  assert(a.setupPath==one && suggested=="Hayes 1.efmsetup" && question.empty());
  assert(b.loadSetup(one) && b.params[FM1::CROSSFADE].getValue()==.7f);
  chosen=one; // The macOS chooser returns the exact existing URL after Replace.
  a.chooseSetup(true,true);
  assert(question.empty()); // No redundant confirmation for the exact target.
  assert(a.setupPath==one && b.loadSetup(one));
  assert(b.params[FM1::CROSSFADE].getValue()==.55f && b.modulationRoute(0).depth==-61);
  FM1 detached;
  detached.params[FM1::CROSSFADE].setValue(.2f);
  chosen=dir+"/Hayes 1";
  confirm=false;
  detached.chooseSetup(true);
  assert(suggested=="My Setup.efmsetup" && question=="Replace Hayes 1?" && detached.setupPath.empty());
  assert(b.loadSetup(one) && b.params[FM1::CROSSFADE].getValue()==.55f);
  confirm=true;
  detached.chooseSetup(true);
  assert(detached.setupPath==one);
  assert(b.loadSetup(one) && b.params[FM1::CROSSFADE].getValue()==.2f);
  a.params[FM1::CROSSFADE].setValue(.7f);
  a.chooseSetup(true);
  chosen=dir+"/missing/Hayes 2";
  a.chooseSetup(true,true);
  assert(a.setupPath==one && question=="Could not save the setup.");
  chosen=two;
  a.params[FM1::CROSSFADE].setValue(-.4f);
  a.chooseSetup(true,true);
  assert(a.setupPath==two && b.setupPath==one);
  assert(b.loadSetup(one) && b.params[FM1::CROSSFADE].getValue()==.7f);
  assert(b.loadSetup(two) && b.params[FM1::CROSSFADE].getValue()==-.4f);
  chosen=dir+"/bad.efmsetup";
  a.chooseSetup(false);
  assert(a.setupPath==two);
  chosen.clear();
  b.chooseSetup(false);
  assert(b.setupPath==two);
  auto* patch=a.dataToJson();
  b.setupPath=one;
  b.dataFromJson(patch);
  assert(b.setupPath==two);
  json_decref(patch);
  auto* setup=json_load_file(two.c_str(),0,nullptr);
  assert(setup && !json_object_get(json_object_get(setup,"state"),"setupPath"));
  json_decref(setup);
  std::cout<<"PASS regular Save, chooser replacement with and without association, Cancel, fresh-name Save As, actual state reload and per-module recall\n";
}
