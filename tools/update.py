from pathlib import Path
p=Path('src/module.cpp');s=p.read_text()
s=s.replace('#include "factory_catalog.hpp"','#include "factory_catalog.hpp"\n#include "native_browser.hpp"')
s=s.replace('  int panelPulse[14]{};', '''  int panelPulse[14]{};
  std::atomic<unsigned> longPanelKeys{0};
  const native_browser::Profile *nativeCatalog = nullptr;
  int nativeTarget = -1, nativeLast = -1, nativeWait = 0, nativeRetries = 0;
  bool nativeBlocked = false;
  void advanceNative() {
    if (!nativeCatalog || nativeTarget < 0 || --nativeWait > 0) return;
    nativeWait = 350;
    std::array<uint16_t,57600> frame;
    fm_lcd(core, frame.data());
    int here = native_browser::slot(*nativeCatalog, frame.data());
    if (here == nativeTarget) { nativeTarget = -1; return; }
    if (here < 0 || here == nativeLast) {
      if (++nativeRetries >= 18) { nativeTarget = -1; nativeBlocked = true; }
      return;
    }
    nativeRetries = 0;
    nativeLast = here;
    fm_enc(core, 6, native_browser::direction(*nativeCatalog, here, nativeTarget));
  }''')
s=s.replace('    catalog = fm_catalog::identify(bytes);','''    catalog = fm_catalog::identify(bytes);
    nativeCatalog = native_browser::identify(bytes);
    nativeTarget = nativeLast = -1;
    nativeBlocked = false;
    longPanelKeys = 0; panelKeys = 0;''')
s=s.replace('          advancePreset();','          advancePreset();\n          advanceNative();')
s=s.replace('    unsigned keyMask = panelKeys.exchange(0);','    unsigned holdMask = longPanelKeys.exchange(0);\n    unsigned keyMask = panelKeys.exchange(0) | holdMask;')
s=s.replace('panelPulse[key] = int(args.sampleRate * .075f);','panelPulse[key] = int(args.sampleRate * ((holdMask & (1u << key)) ? .9f : .075f));')
s=s.replace('  int groupOffset = 0;', '''  const native_browser::Profile *native = nullptr;
  std::shared_ptr<window::Image> atlas;
  bool nativeBusy = false, nativeBlocked = false;
  int groupOffset = 0;
  void chooseNative(const native_browser::Item &item) {
    std::lock_guard<std::mutex> lock(m->guard);
    if (!m->core || !native || native != m->nativeCatalog || observed != m->generation.load()) return;
    m->nativeBlocked = false;
    m->nativeTarget = -1;
    switch (item.action) {
    case 3:
      m->nativeTarget = item.id;
      m->nativeLast = -1; m->nativeWait = m->nativeRetries = 0;
      break;
    case 2: m->longPanelKeys.fetch_or(1u << item.id); break;
    case 0: m->panelKeys.fetch_or(1u << item.id); break;
    default: fm_enc(m->core, item.id, item.action); break;
    }
  }''')
s=s.replace('    mappedBank = m->catalog;', '''    mappedBank = m->catalog;
    native = m->nativeCatalog;
    atlas.reset();
    nativeBusy = nativeBlocked = false;''')
s=s.replace('    if (!infoOpen && presetsOpen) followNativeSlot();','''    if (!infoOpen && presetsOpen) followNativeSlot();
    if (native && presetsOpen) {
      if (!atlas && native->tileWidth && pluginInstance)
        atlas = APP->window->loadImage(asset::plugin(pluginInstance, std::string("res/browse/") + native->art));
      std::lock_guard<std::mutex> lock(m->guard);
      if (native == m->nativeCatalog) {
        lastRequested = native_browser::slot(*native, m->lcd.data());
        nativeBusy = m->nativeTarget >= 0;
        nativeBlocked = m->nativeBlocked;
      }
    }''')
s=s.replace('      else if (mappedBank) {','''      else if (native) {
        if (e.pos.x < split()) groupOffset = clamp(groupOffset+delta,0,std::max(0,int(native->groups.size())-rows()));
        else presetOffset = clamp(presetOffset+delta,0,std::max(0,int(native->groups[category].items.size())-rows()));
      } else if (mappedBank) {''',1)
s=s.replace('      if (presetsOpen && mappedBank && !m->picking && pos.x >= width() - 30)', '''      if (presetsOpen && native && !m->picking) {
        if (pos.x < split() && int(native->groups.size()) > rows()) {
          int end=int(native->groups.size())-1;
          groupOffset=(groupOffset+rows()>end)?0:groupOffset+rows();
        } else if (pos.x >= width()-30) {
          int next = presetOffset/rows()+(pos.x < width()-15 ? -1 : 1);
          int end=(int(native->groups[category].items.size())-1)/rows();
          presetOffset=clamp(next,0,end)*rows();
        }
      } else if (presetsOpen && mappedBank && !m->picking && pos.x >= width() - 30)''')
s=s.replace('    } else if (presetsOpen && mappedBank) {','''    } else if (presetsOpen && native) {
      if (pos.x < split()) {
        int g=groupOffset+row;
        if (g<int(native->groups.size())) { category=g; presetOffset=0; }
      } else {
        const auto &items=native->groups[category].items;
        if (row+presetOffset<int(items.size())) chooseNative(items[row+presetOffset]);
      }
    } else if (presetsOpen && mappedBank) {''',1)
s=s.replace('if (mappedBank || m->shrub)', 'if (mappedBank || native || m->shrub)').replace('bool hasPresets = mappedBank || m->shrub;', 'bool hasPresets = mappedBank || native || m->shrub;')
a=s.index('    if (presetsOpen && mappedBank) {\n      label(')
s=s[:a]+s[a:].replace('    if (presetsOpen && mappedBank) {','''    if (presetsOpen && native) {
      const auto &items = native->groups[category].items;
      int pages=(int(items.size())+rows()-1)/rows();
      label(0,13,split(),int(native->groups.size())>rows()?"Group >":"Group");
      std::string heading=nativeBlocked?"See Browse":(nativeBusy?"Loading":native->groups[category].name);
      if (pages>1) {
        heading = (nativeBusy || nativeBlocked) ? heading : (std::to_string(1+presetOffset/rows())+"/"+std::to_string(pages));
        label(w-30,13,15,"<"); label(w-15,13,15,">");
      }
      label(split(),13,w-split()-(pages>1?30:0),heading);
      for (int i=0;i<rows();++i) {
        float y=25+i*rowH;
        if (i+groupOffset<int(native->groups.size()))
          label(0,y,split(),native->groups[i+groupOffset].name,i+groupOffset==category);
        if (i+presetOffset>=int(items.size())) continue;
        const auto &item=items[i+presetOffset];
        if (item.action!=3) { label(split(),y,w-split(),item.name); continue; }
        label(split(),y,w-split(),atlas?"":std::to_string(item.id+1),item.id==lastRequested);
        if (atlas) {
          float scale=std::min((w-split()-5)/native->tileWidth,10.f/native->tileHeight);
          float tw=native->tileWidth*scale, th=native->tileHeight*scale;
          float x=split()+3, top=y+(rowH-th)/2;
          nvgSave(vg);
          nvgIntersectScissor(vg,x,top,tw,th);
          auto fill=nvgImagePattern(vg,x-(item.id%8)*tw,top-(item.id/8)*th,
                    8*tw,((native->stamps.size()+7)/8)*th,0,atlas->handle,1);
          nvgBeginPath(vg); nvgRect(vg,x,top,tw,th); nvgFillPaint(vg,fill); nvgFill(vg); nvgRestore(vg);
        }
      }
    } else if (presetsOpen && mappedBank) {''',1)
s=s.replace('label(0, 13, split(), "Category");\n      label(split(), 13, w - split() - 30, "Patches");','label(0, 13, split(), mappedBank->protector ? "Style" : "Category");\n      label(split(), 13, w - split() - 30, mappedBank->protector ? "Songs" : "Patches");',1)
p.write_text(s)
