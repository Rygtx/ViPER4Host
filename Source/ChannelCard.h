#pragma once
#include "Controls.h"

namespace viperhost::ui
{
struct ChannelCard final : Card
{
    explicit ChannelCard(State& s)
        : Card(s,channelOn,headphones,aqua,{leftGain,rightGain,pan}),
          link("channel.link",smallButton(*this,"channel.link",colour))
    {
        headerLimit = 205;
        link.setComponentID("linkChannels");
        link.setClickingTogglesState(true);
        link.onClick = [this]{ finish(); };
        addAndMakeVisible(link);
        connect(leftGain,rightGain);
        connect(rightGain,leftGain);
    }
    ~ChannelCard() override { finish(); }
    void connect(Key from,Key to)
    {
        auto& source = control(from);
        auto& target = control(to);
        source.slider.onDragStart = [this,&source,&target]
        {
            if (!link.getToggleState() || leader) return;
            leader = &source.slider;
            offset = target.slider.getValue()-leader->getValue();
            partner.begin(target.slider);
        };
        source.slider.onValueChange = [this,&source]
        {
            source.refresh();
            // APVTS value callbacks outside a local gesture never mirror a
            // host edit. Derive every move from the original dB difference.
            if (leader==&source.slider) partner.set(leader->getValue()+offset);
        };
        source.slider.onDragEnd = [this,&source]{ if (leader==&source.slider) finish(); };
    }
    void finish() { partner.end(); leader=nullptr; }
    void finishEdit() override { finish(); }
    void resized() override
    {
        Card::resized();
        link.setBounds(209,14,77,30);
    }
    void translateControls() override
    {
        Card::translateControls();
        link.setTitle(tr(*this,link.getName()));
        link.setTooltip(tr(*this,"channel.linkHint"));
    }
    Action link;
    ParameterSlider* leader = nullptr;
    double offset = 0;
    AxisDrag partner;
};
}
