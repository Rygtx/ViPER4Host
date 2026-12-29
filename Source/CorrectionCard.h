#pragma once
#include "Controls.h"
#include "Correction.h"

namespace viperhost::ui
{
struct CorrectionCard final : Card
{
    CorrectionCard(State& state, Correction& fx, Key k)
        : Card(state,k,k==irOn ? layers : headphones,k==irOn ? aqua : peach,{}), source(fx),
          open(u8"载入",action(true)), remove(u8"清除",action(false))
    {
        if (k==irOn) addAndMakeVisible(controls.add(new Control(state,irCross,colour)));
        addAndMakeVisible(open);
        addAndMakeVisible(remove);
        open.setComponentID(String(defs[k].id)+"Load");
        remove.setComponentID(String(defs[k].id)+"Clear");
        open.onClick = [this]
        {
            chooser = std::make_unique<FileChooser>(tr(*this,titleOf(key)),File(),
                key==irOn ? "*.wav;*.irs" : "*.vdc;*.txt");
            chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                [safe=Component::SafePointer<CorrectionCard>(this)](const FileChooser& dialog)
                {
                    const auto file = dialog.getResult();
                    if (!safe || file==File()) return;
                    safe->failed = !safe->source.load(safe->key,file);
                    safe->update(safe->hz);
                });
        };
        remove.onClick = [this] { source.clear(key); failed=false; update(hz); };
        update(0);
    }
    Action::Painter action(bool load)
    {
        return [this,load](Graphics& g,Box b,bool over,bool)
        {
            auto text = load ? tr(*this,u8"载入")+(key==irOn ? " WAV / IRS" : " VDC") : tr(*this,u8"清除");
            if (load)
            {
                g.setColour(wash(colour,over ? 0.16f : 0.10f));
                g.fillRoundedRectangle(b.reduced(1),11);
            }
            else
                plate(g,b.reduced(1),11,over ? wash(pink,0.09f) : white,over ? pink : rim,0);
            label(g,text,b,14,load ? accentText(colour) : over ? accentText(pink) : muted,true);
        };
    }
    void translateControls() override
    {
        Card::translateControls();
        open.setTitle(tr(*this,u8"载入")+" "+tr(*this,titleOf(key)));
        remove.setTitle(tr(*this,u8"清除")+" "+tr(*this,titleOf(key)));
        open.setTooltip(key==irOn ? "WAV / IRS   1-2 ch   16-262144" : "VDC   SR_44100 / SR_48000");
        remove.setTooltip(tr(*this,u8"清除"));
    }
    void update(int rate)
    {
        hz = rate;
        data = source.info(key);
        remove.setEnabled(data.name.isNotEmpty());
        remove.setAlpha(remove.isEnabled() ? 1.0f : 0.45f);
        repaint();
    }
    void resized() override
    {
        toggle->setBounds(292,11,52,35);
        open.setBounds(20,100,202,38);
        remove.setBounds(231,100,107,38);
        if (key==irOn) control(irCross).setBounds(16,164,327,56);
    }
    void paint(Graphics& g) override
    {
        Card::paint(g);
        const bool mismatch = hz>0 && (key==irOn ? data.rate && hz!=data.rate : !Correction::supportsProfile(hz));
        const String suffix = data.rate ? "  /  "+String(data.rate)+" Hz" : "";
        label(g,data.name.isEmpty() ? tr(*this,u8"未载入文件") : data.name+suffix,
              {16,57,327,32},15,ink,true);
        const String status = failed ? tr(*this,u8"格式或数据无效") :
            mismatch ? tr(*this,u8"采样率不匹配") : key==ddcOn ? tr(*this,u8"仅支持 44.1 / 48 kHz") : String();
        label(g,status,{14,key==ddcOn ? 163.0f : 138.0f,331,25},13,failed||mismatch ? accentText(pink) : muted,true);
        if (key==ddcOn) label(g,tr(*this,u8"未加载或采样率不匹配时直通"),{14,192,331,25},13,muted);
    }
    Correction& source;
    Correction::Info data;
    Action open,remove;
    int hz = 0;
    bool failed = false;
    std::unique_ptr<FileChooser> chooser;
};
}
