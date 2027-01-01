#pragma once
#include "CorrectionCard.h"

namespace viperhost::ui
{
// Navigation shares the existing cards, switches and translated names. There
// are no duplicate attachments and visiting a module cannot change its sound.
struct EffectBrowser final : Component
{
    enum class Status { off, on, waiting, fixed };
    struct Entry
    {
        Card& card;
        int page, section;
        Action jump;
        Status status = Status::off;
        Entry(Card& item, int p, int s)
            : card(item), page(p), section(s),
              jump(titleOf(item.key),[this](Graphics& g,Box b,bool over,bool)
              {
                  const bool on = status==Status::on;
                  const auto colour = blocked() ? Colour(0xffad5227) : solid(card.colour);
                  if (on || blocked() || over)
                  {
                      g.setColour(wash(colour,over ? 0.15f : 0.075f));
                      g.fillRoundedRectangle(b.reduced(1,2),10);
                  }
                  if (blocked())
                  {
                      g.setColour(colour);
                      g.fillEllipse(7,b.getCentreY()-8,16,16);
                      label(g,"!",{7,b.getCentreY()-9,16,18},14,white,true);
                  }
                  else
                  {
                      g.setColour(on ? colour : muted);
                      if (on) g.fillEllipse(10,b.getCentreY()-5,10,10);
                      else if (status==Status::fixed) icon(g,shield,{7,b.getCentreY()-8,16,16},muted);
                      else g.drawEllipse(11,b.getCentreY()-4,8,8,1.3f);
                  }
                  label(g,jump.getTitle(),b.withTrimmedLeft(29).withTrimmedRight(24),15,
                        on || over || blocked() ? ink : muted,on || over,Justification::centredLeft);
                  icon(g,style::next,{b.getRight()-21,b.getCentreY()-8,16,16},over ? colour : muted);
              })
        {
            jump.setComponentID("jump-"+String(defs[card.key].id));
        }
        String reason;
        bool blocked() const { return status==Status::waiting; }
        String hint() const { return blocked() ? reason : effectHelp(card.key); }
        void translateControl()
        {
            jump.setTitle(tr(jump,titleOf(card.key)));
            jump.setTooltip(tr(jump,hint()));
            const auto state = status==Status::fixed ? "master.alwaysOn" : blocked() ? "overview.unavailable"
                             : status==Status::on ? "overview.enabled" : "state.off";
            jump.setDescription(tr(jump,state) + "  " + jump.getTooltip());
        }
    };

    EffectBrowser() : launch("overview.title",[this](Graphics& g,Box b,bool over,bool selected)
    {
        const auto accent = blocked ? Colour(0xffad5227) : accentText(purple);
        plate(g,b.reduced(1.5f),13,wash(purple,over || selected ? 0.14f : 0.065f),
              selected || over ? purple : rim,0);
        icon(g,layers,{12,b.getCentreY()-9,18,18},accent);
        label(g,launch.getTitle(),b.withTrimmedLeft(34).withTrimmedRight(46),15,ink,true);
        auto badge = b.withTrimmedLeft(b.getWidth()-43).withSizeKeepingCentre(31,24).translated(-4,0);
        g.setColour(accent);
        g.fillRoundedRectangle(badge,9);
        label(g,String(count)+(blocked ? "!" : ""),badge,13.5f,white,true);
    })
    {
        setComponentID("effectBrowser");
        launch.setComponentID("showEffects");
        launch.setToggleable(true);
    }

    void add(Card& card,int page,int section)
    {
        auto* item = entries.add(new Entry(card,page,section));
        addAndMakeVisible(item->jump);
        item->jump.onClick = [this,item]{ navigate(*item); };
    }

    void layout(const OwnedArray<Action>& tabs)
    {
        groups.clear();
        // The three columns contain 8, 8 and 9 effects, respectively.
        const int starts[] {0,2,4,7};
        for (int col=0; col<3; ++col)
        {
            const int left = 12 + 248*col;
            int y = 11;
            const int height = col==2 ? 41 : 50;
            for (int p=starts[col]; p<starts[col+1]; ++p)
            {
                groups.push_back({tabs[p],{left,y,212,28}});
                y += 28;
                for (auto* e : entries)
                    if (e->page==p)
                    {
                        e->jump.setBounds(left,y,212,height);
                        e->jump.setExplicitFocusOrder(1+entries.indexOf(e));
                        y += height;
                    }
                y += 9;
            }
        }
    }
    void paint(Graphics& g) override
    {
        for (int col=0; col<3; ++col)
            plate(g,{1.0f+col*248,1,234,(float)getHeight()-5},19);
        for (const auto& group : groups)
        {
            const auto b = group.bounds.toFloat();
            label(g,group.tab->getTitle(),b.withTrimmedLeft(9),15.5f,accentText(purple),true,Justification::centredLeft);
            g.setColour(rim);
            g.drawHorizontalLine(group.bounds.getBottom()-1,b.getX()+8,b.getRight()-8);
        }
    }
    void update(bool translateAll=false)
    {
        int total = 0, warnings = 0;
        for (auto* e : entries)
        {
            auto& card = e->card;
            const bool enabled = card.toggle && card.toggle->button.getToggleState();
            const String reason = !enabled ? String() : !card.isEnabled() ? String("file.rateMismatch")
                                                                         : card.inactiveReason();
            const auto state = !card.toggle ? Status::fixed : !enabled ? Status::off
                             : reason.isNotEmpty() ? Status::waiting : Status::on;
            if (translateAll || state != e->status || reason != e->reason)
            {
                e->status = state;
                e->reason = reason;
                e->translateControl();
                if (card.toggle)
                {
                    auto& toggle = *card.toggle;
                    toggle.waiting = e->blocked();
                    toggle.button.setDescription(e->jump.getDescription());
                    toggle.button.setTooltip(e->jump.getTitle()+"\n"+e->jump.getTooltip());
                    toggle.button.repaint();
                }
                e->jump.repaint();
            }
            total += state==Status::on || e->blocked();
            warnings += e->blocked();
        }
        if (translateAll || count!=total || blocked!=warnings)
        {
            count = total;
            blocked = warnings;
            launch.setTitle(tr(launch,"overview.title"));
            launch.setTooltip(tr(launch,"overview.enabled")+"  "+String(total)
                +(warnings ? "    "+tr(launch,"overview.unavailable")+"  "+String(warnings) : String())
                +"\n"+tr(launch,"overview.navigation"));
            launch.setDescription(launch.getTooltip());
            launch.repaint();
        }
        if (translateAll) repaint();
    }

    struct Group { Action* tab; Rectangle<int> bounds; };
    Action launch;
    std::vector<Group> groups;
    OwnedArray<Entry> entries;
    std::function<void(Entry&)> navigate;
    int count = 0, blocked = 0;
};
}
