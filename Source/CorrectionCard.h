#pragma once
#include "Controls.h"
#include "Correction.h"

namespace viperhost::ui
{
struct CorrectionCard final : Card, FileDragAndDropTarget, SettableTooltipClient
{
    CorrectionCard(State& state, Correction& fx, Key k)
        : Card(state,k,k==irOn ? layers : headphones,k==irOn ? aqua : peach,{}), source(fx),
          open("file.load",action(true)), remove("file.clear",action(false))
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
        remove.onClick = [this]
        {
            source.clear(key);
            failed=false;
            update(hz);
            if (onFileChanged) onFileChanged();
        };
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
        if (!failed && onFileChanged) onFileChanged();
    }
    void paintOverChildren(Graphics& g) override
    {
        if (!hovering) return;
        auto b = getLocalBounds().toFloat().reduced(4);
        plate(g,b,16,wash(colour,0.08f).withAlpha(0.94f),colour,0);
        label(g,tr(*this,"file.drop"),b,18,accentText(colour),true);
    }
    Action::Painter action(bool load)
    {
        return [this,load](Graphics& g,Box b,bool over,bool)
        {
            auto text = load ? tr(*this,"file.load") : tr(*this,"file.clear");
            if (load)
            {
                g.setColour(wash(colour,over ? 0.16f : 0.10f));
                g.fillRoundedRectangle(b.reduced(1),11);
                if (data.name.isEmpty())
                    text = tr(*this,"file.dropOrLoad") + (key==irOn ? "    WAV / IRS" : "    VDC / TXT");
            }
            else
                plate(g,b.reduced(1),11,over ? wash(pink,0.09f) : white,over ? pink : rim,0);
            label(g,text,b,14,load ? accentText(colour) : over ? accentText(pink) : muted,true);
        };
    }
    void translateControls() override
    {
        Card::translateControls();
        open.setTitle(tr(*this,"file.load")+" "+tr(*this,titleOf(key)));
        remove.setTitle(tr(*this,"file.clear")+" "+tr(*this,titleOf(key)));
        open.setTooltip(tr(*this,key==irOn ? "file.irInfo" : "file.ddcInfo"));
        remove.setTooltip(tr(*this,"file.clear"));
    }
    void update(int rate)
    {
        hz = rate;
        if (failureRevision!=source.revision.load()) failed=false;
        data = source.info(key);
        setTooltip(data.name);
        remove.setVisible(data.name.isNotEmpty());
        resized();
        open.repaint();
        repaint();
    }
    void resized() override
    {
        toggle->setBounds(getWidth()-67,11,52,35);
        auto row = getLocalBounds().reduced(20,0).withY(59).withHeight(48);
        if (data.name.isNotEmpty())
        {
            remove.setBounds(row.removeFromRight(87));
            row.removeFromRight(8);
            row = row.removeFromRight(98);
        }
        open.setBounds(row);
        if (key==irOn) control(irCross).setBounds(16,131,getWidth()-32,56);
    }
    String status() const
    {
        if (failed) return tr(*this,data.name.isEmpty() ? "file.invalid" : "file.loadFailed");
        if (mismatch()) return tr(*this,"file.rateMismatch");
        const bool on = toggle->button.getToggleState();
        if (data.name.isEmpty() && on) return tr(*this,"file.missing");
        if (data.name.isNotEmpty() && !on) return tr(*this,"file.loaded");
        return {};
    }
    bool mismatch() const
    {
        return hz>0 && (key==irOn ? data.rate && hz!=data.rate : !Correction::supportsProfile(hz));
    }
    void paint(Graphics& g) override
    {
        Card::paint(g);
        if (data.name.isNotEmpty())
        {
            Box name(24,59,(float)open.getX()-64,48);
            if (data.rate)
                label(g,String(data.rate)+" Hz",name.removeFromRight(100),14,mismatch() ? accentText(pink) : muted,true,
                      Justification::centredRight);
            label(g,data.name,name,15,ink,true,Justification::centredLeft);
        }
        const bool warning = failed || mismatch() || (data.name.isEmpty() && toggle->button.getToggleState());
        const auto message = status();
        if (key==ddcOn)
            label(g,message.isEmpty() ? tr(*this,"file.supportedRates") : message,
                  {24,112,684,32},14,warning ? accentText(pink) : muted,warning,Justification::centredLeft);
        else if (message.isNotEmpty())
            label(g,message,{246,10,401,36},13.5f,warning ? accentText(pink) : muted,true,Justification::centredRight);
    }
    Correction& source;
    String inactiveReason() const override
    {
        if (data.name.isEmpty()) return "file.missing";
        return mismatch() ? "file.rateMismatch" : String();
    }
    std::function<void()> onFileChanged;
    Correction::Info data;
    Action open,remove;
    int hz = 0;
    unsigned failureRevision = 0;
    bool failed = false, hovering = false;
    std::unique_ptr<FileChooser> chooser;
};
}
