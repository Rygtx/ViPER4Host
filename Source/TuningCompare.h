#pragma once
#include "Controls.h"
#include "Processor.h"

namespace viperhost::ui
{
// Only the inactive slot needs storage. The active slot is always the host's
// current set of parameters, so edits and preset saves follow the visible UI.
struct TuningCompare final : Component
{
    explicit TuningCompare(Processor& p) : processor(p)
    {
        setComponentID("tuningCompare");
        for (auto* action : {&capture,&a,&b,&finish})
        {
            addChildComponent(action);
            action->setComponentID(action->getName());
        }
        capture.onClick = [this]
        {
            if (other) return;
            beforeChange();
            revision = processor.correction.revision.load();
            other = processor.readValues();
            editingA = false;
            refresh();
            if (b.isShowing()) b.grabKeyboardFocus();
        };
        a.onClick = [this]{ select(true); };
        b.onClick = [this]{ select(false); };
        finish.onClick = [this]
        {
            clear();
            if (capture.isShowing()) capture.grabKeyboardFocus();
        };
        a.setToggleable(true);
        b.setToggleable(true);
        refresh();
    }
    void resized() override
    {
        capture.setBounds(132,0,142,getHeight());
        a.setBounds(0,0,65,getHeight());
        b.setBounds(69,0,65,getHeight());
        finish.setBounds(138,0,136,getHeight());
    }
    void paint(Graphics& g) override
    {
        if (!other)
            label(g,"ViPERDSP  /  " JucePlugin_VersionString,{0,0,127,(float)getHeight()},13,muted,true);
    }
    void update()
    {
        // File replacement, successful recall and restoreDefaults all publish
        // a new correction revision, even if the recalled project has no IR.
        if (other && revision!=processor.correction.revision.load()) clear();
    }
    void select(bool wantA)
    {
        update();
        if (!other || editingA==wantA) return;
        beforeChange();
        processor.swapTuning(*other);
        editingA = wantA;
        refresh();
    }
    void clear()
    {
        other.reset();
        refresh();
    }
    void refresh()
    {
        capture.setVisible(!other);
        for (auto* c : {&a,&b,&finish}) c->setVisible(other.has_value());
        a.setToggleState(editingA,dontSendNotification);
        b.setToggleState(!editingA,dontSendNotification);
        for (auto* c : {&capture,&a,&b,&finish})
        {
            c->setTitle(tr(*this,c->getName()));
            c->setTooltip(tr(*this,c==&finish ? "ab.endHint" : c==&capture ? "ab.startHint" : "ab.swapHint"));
        }
        repaint();
    }
    String hint() const
    {
        if (finish.isMouseOver() || finish.hasKeyboardFocus(false)) return "ab.endHint";
        return other ? "ab.swapHint" : "ab.startHint";
    }
    Processor& processor;
    std::optional<Values> other;
    unsigned revision = 0;
    bool editingA = false;
    std::function<void()> beforeChange;
    Action capture {"ab.start",smallButton(*this,"ab.start",purple)};
    Action a {"ab.a",smallButton(*this,"ab.a",purple)};
    Action b {"ab.b",smallButton(*this,"ab.b",purple)};
    Action finish {"ab.end",smallButton(*this,"ab.end",muted)};
};
}
