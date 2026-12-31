#pragma once
#include "Controls.h"
#include "Correction.h"

namespace viperhost::ui
{
struct CorrectionCard final : Card, FileDragAndDropTarget, SettableTooltipClient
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
                    safe->loadFile(file);
                });
        };
        remove.onClick = [this] { source.clear(key); failed=false; update(hz); };
        update(0);
    }
    bool isInterestedInFileDrag(const StringArray& files) override
    {
        return files.size()==1 && File(files[0]).hasFileExtension(key==irOn ? "wav;irs" : "vdc;txt");
    }
    void fileDragEnter(const StringArray& paths,int,int) override
    {
        hovering = isInterestedInFileDrag(paths);
        repaint();
    }
    void fileDragExit(const StringArray&) override { hovering = false; repaint(); }
    void filesDropped(const StringArray& files,int,int) override
    {
        hovering = false;
        if (isInterestedInFileDrag(files)) loadFile(File(files[0]));
        else repaint();
    }
    void loadFile(const File& file)
    {
        failed = !source.load(key,file);
        failureRevision = source.revision.load();
        update(hz);
    }
    void paintOverChildren(Graphics& g) override
    {
        if (!hovering) return;
        auto b = getLocalBounds().toFloat().reduced(4);
        plate(g,b,16,wash(colour,0.08f).withAlpha(0.94f),colour,0);
        label(g,tr(*this,u8"松开载入文件"),b,18,accentText(colour),true);
    }
    Action::Painter action(bool load)
    {
        return [this,load](Graphics& g,Box b,bool over,bool)
        {
            auto text = load ? tr(*this,u8"载入")+(key==irOn ? " WAV / IRS" : " VDC / TXT") : tr(*this,u8"清除");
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
        open.setTooltip(key==irOn ? "WAV / IRS   1–2 ch   16–262144   ≤ 4 MiB" : "VDC / TXT   SR_44100 / SR_48000   ≤ 64 KiB");
        remove.setTooltip(tr(*this,u8"清除"));
    }
    void update(int rate)
    {
        hz = rate;
        if (failureRevision!=source.revision.load()) failed=false;
        data = source.info(key);
        setTooltip(data.name);
        setAvailable(remove,data.name.isNotEmpty());
        repaint();
    }
    void resized() override
    {
        toggle->setBounds(292,11,52,35);
        open.setBounds(20,100,202,38);
        remove.setBounds(231,100,107,38);
        if (key==irOn) control(irCross).setBounds(16,164,327,56);
    }
    String status() const
    {
        if (failed) return tr(*this,data.name.isEmpty() ? u8"格式或数据无效" : u8"载入失败，已保留原文件");
        if (mismatch()) return tr(*this,u8"采样率不匹配，当前直通");
        const bool on = toggle->button.getToggleState();
        if (data.name.isEmpty() && on) return tr(*this,u8"尚未载入文件，当前直通");
        if (data.name.isNotEmpty() && !on) return tr(*this,u8"已载入，打开右上角开关试听");
        return {};
    }
    bool mismatch() const
    {
        return hz>0 && (key==irOn ? data.rate && hz!=data.rate : !Correction::supportsProfile(hz));
    }
    void paint(Graphics& g) override
    {
        Card::paint(g);
        Box name(16,57,327,32);
        if (data.rate)
            label(g,String(data.rate)+" Hz",name.removeFromRight(93),14,mismatch() ? accentText(pink) : muted,true,
                  Justification::centredRight);
        label(g,data.name.isEmpty() ? tr(*this,u8"将文件拖到这里或点击载入") : data.name,name,15,ink,true);
        const bool warning = failed || mismatch() || (data.name.isEmpty() && toggle->button.getToggleState());
        label(g,status(),{14,key==ddcOn ? 163.0f : 138.0f,331,25},13,warning ? accentText(pink) : muted,true);
        if (key==ddcOn) label(g,tr(*this,u8"仅支持 44.1 / 48 kHz"),{14,192,331,25},13,muted);
    }
    Correction& source;
    Correction::Info data;
    Action open,remove;
    int hz = 0;
    unsigned failureRevision = 0;
    bool failed = false, hovering = false;
    std::unique_ptr<FileChooser> chooser;
};
}
