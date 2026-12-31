#pragma once
#include "Controls.h"

namespace viperhost::ui
{
// The graph shows the requested gains on ViPER's fixed frequency grids.
// It is neither an FFT nor a prediction of the combined filter response.
struct GraphicPlot final : Component
{
    explicit GraphicPlot(State& s) : state(s)
    {
        setComponentID("graphicPlot");
        setWantsKeyboardFocus(true);
        setRepaintsOnMouseActivity(true);
        setMouseCursor(MouseCursor::CrosshairCursor);
    }
    ~GraphicPlot() override { finish(); }

    void setBank(int index)
    {
        finish();
        links.clear();
        grid = graphicBanks[index];
        selected = selections[index];
        bank = index;
        hover = -1;
        clearHistory();
        for (int i=0; i<grid.size; ++i)
        {
            const auto name = titleOf(keyAt(i));
            hz[i] = name.getFloatValue() * (name.endsWithChar('k') ? 1000 : 1);
            auto* parameter = state.getParameter(defs[keyAt(i)].id);
            auto* link = links.add(new ParameterAttachment(*parameter,[this,i](float v)
            {
                levels[i] = v;
                if (initialising) return;
                // A host edit supersedes the saved curve. Never undo automation.
                if (!writing) clearHistory();
                changed();
            }));
            const ScopedValueSetter<bool> guard(initialising,true);
            link->sendInitialUpdate();
        }
        changed();
    }

    Key keyAt(int i) const { return offsetKey(grid.start,i); }
    String frequency(int i) const
    {
        auto name = titleOf(keyAt(i));
        return name.endsWithChar('k') ? name.dropLastCharacters(1)+" kHz" : name+" Hz";
    }
    String value(int i) const { return defs[keyAt(i)].format(levels[i]); }
    Box plot() const { return getLocalBounds().toFloat().withTrimmedLeft(42).withTrimmedRight(24)
                                             .withTrimmedTop(12).withTrimmedBottom(25); }
    float xFor(float f) const { return plot().getX()+plot().getWidth()*std::log10(f/20)/3; }
    float yFor(float db) const { return plot().getCentreY()-plot().getHeight()*db/24; }
    Point<float> point(int i) const { return {xFor(hz[i]),yFor(levels[i])}; }
    int nearest(float x) const
    {
        for (int i=1; i<grid.size; ++i)
            if (x < (xFor(hz[i-1])+xFor(hz[i]))*0.5f) return i-1;
        return grid.size-1;
    }
    void select(int i)
    {
        selections[bank] = selected = jlimit(0,grid.size-1,i);
        changed();
    }
    void changed()
    {
        if (onChange) onChange();
        repaint();
    }
    bool flat() const
    {
        return std::all_of(levels.begin(),levels.begin()+grid.size,[](float db){ return std::abs(db)<0.05f; });
    }

    void paint(Graphics& g) override
    {
        const auto b = plot();
        const auto area = getLocalBounds().toFloat();
        g.setColour(wash(pink,0.045f));
        g.fillRoundedRectangle(area,12);
        if (hasKeyboardFocus(false))
        {
            g.setColour(pink.withAlpha(0.6f));
            g.drawRoundedRectangle(area.reduced(1),12,1.2f);
        }
        for (int db : {-12,-6,0,6,12})
        {
            const float y = yFor((float)db);
            g.setColour(wash(ink,db==0 ? 0.28f : 0.09f));
            g.drawLine(b.getX(),y,b.getRight(),y,db==0 ? 1.4f : 1);
            label(g,db==0 ? "0 dB" : (db>0 ? "+" : "")+String(db),{1,y-10,36,20},13,muted,db==0);
        }
        for (int f : {20,50,100,200,500,1000,2000,5000,10000,20000})
        {
            const float x = xFor((float)f);
            g.setColour(wash(ink,0.09f));
            g.drawLine(x,b.getY(),x,b.getBottom());
            label(g,f<1000 ? String(f) : String(f/1000)+"k",{x-20,b.getBottom()+2,40,21},13,muted);
        }

        const int hot = hover<0 || dragging ? selected : hover;
        g.setColour(pink.withAlpha(0.10f));
        g.fillRoundedRectangle(point(hot).x-8,b.getY(),16,b.getHeight(),6);
        // Tangents vanish at extrema, keeping the curve within neighbouring gains.
        auto slope = [this](int i)
        {
            if (i==0 || i==grid.size-1) return 0.0f;
            auto a = point(i)-point(i-1), b = point(i+1)-point(i);
            float u = a.y/a.x, v = b.y/b.x;
            return u*v>0 ? 2*u*v/(u+v) : 0.0f;
        };
        Path curve;
        curve.startNewSubPath(point(0));
        for (int i=1; i<grid.size; ++i)
        {
            const auto a = point(i-1), z = point(i);
            const float dx = (z.x-a.x)/3;
            curve.cubicTo(a.x+dx,a.y+dx*slope(i-1),z.x-dx,z.y-dx*slope(i),z.x,z.y);
        }
        Path fill = curve;
        fill.lineTo(point(grid.size-1).x,b.getCentreY());
        fill.lineTo(point(0).x,b.getCentreY());
        fill.closeSubPath();
        ColourGradient grad(pink.withAlpha(0.38f),0,b.getY(),pink.withAlpha(0.32f),0,b.getBottom(),false);
        grad.addColour(0.5,pink.withAlpha(0.08f));
        g.setGradientFill(grad);
        g.fillPath(fill);
        line(g,curve,solid(pink),2.4f);
        for (int i=0; i<grid.size; ++i)
        {
            const bool active = i==selected || i==hot;
            const float d = active ? 13.0f : grid.size>15 ? 8.0f : 10.0f;
            const auto dot = Box(d,d).withCentre(point(i));
            g.setColour(active ? solid(pink) : white);
            g.fillEllipse(dot);
            g.setColour(active ? white : solid(pink));
            g.drawEllipse(dot,1.8f);
            if (i==selected) g.fillEllipse(dot.reduced(4));
        }
        if (hover>=0 || dragging)
        {
            auto p = point(hot);
            const float y = p.y>b.getCentreY() ? p.y-37 : p.y+12;
            const auto bubble = Box(jlimit(4.0f,area.getWidth()-146,p.x-71),y,142,25);
            g.setColour(ink);
            g.fillRoundedRectangle(bubble,8);
            label(g,frequency(hot)+"   "+value(hot),bubble,13.5f,white,true);
        }
    }

    void mouseMove(const MouseEvent& e) override
    {
        const int i = nearest(e.position.x);
        const bool node = e.position.getDistanceFrom(point(i))<=10;
        setMouseCursor(node ? MouseCursor::UpDownResizeCursor :
                       e.position.y>plot().getBottom()+8 ? MouseCursor::PointingHandCursor : MouseCursor::CrosshairCursor);
        if (hover!=i) { hover=i; repaint(); }
    }
    void mouseExit(const MouseEvent&) override { hover = -1; repaint(); }
    void beginLevelDrag(float y,bool precise)
    {
        finish();
        locked = dragging = true;
        fine = precise;
        anchorY = y;
        startDb = levels[selected];
    }
    void dragLevel(float y)
    {
        if (!dragging || !locked) return;
        const float delta = (anchorY-y)*24/plot().getHeight();
        change(selected,startDb+delta*(fine ? 0.15f : 1));
    }
    void mouseDown(const MouseEvent& e) override
    {
        if (!e.mods.isLeftButtonDown() || e.getNumberOfClicks()!=1) return;
        finish();
        select(nearest(e.position.x));
        const bool node = e.position.getDistanceFrom(point(selected))<=10;
        // The 20 kHz and -12 dB ticks lie on the right and bottom edges,
        // which Rectangle::contains otherwise excludes.
        if (!node && !plot().expanded(0.5f).contains(e.position)) return;
        beginLevelDrag(e.position.y,e.mods.isShiftDown());
        locked = fine || node;
        strokeStart = e.position;
        painting = false;
    }
    void mouseDrag(const MouseEvent& e) override
    {
        if (!dragging) return;
        if (locked) return dragLevel(e.position.y);
        // Keep a click (or a little hand movement) selection-only. Once a
        // stroke is deliberate, include its starting point in the undo step.
        if (!painting)
        {
            if (e.position.getDistanceFrom(strokeStart)<3) return;
            painting = true;
            change(selected,dbAt(strokeStart.y));
        }
        // Interpolate skipped bands even when the pointer crosses the entire
        // plot in one event. Paint in log-frequency space in either direction.
        const int end = nearest(e.position.x);
        const int step = end>selected ? 1 : -1;
        const float last = levels[selected], target = dbAt(e.position.y);
        const float x = xFor(hz[selected]), span = xFor(hz[end])-x;
        for (int i=selected; i!=end; )
        {
            i+=step;
            change(i,std::lerp(last,target,(xFor(hz[i])-x)/span));
        }
        if (selected==end) change(end,target);
        select(end);
    }
    void mouseUp(const MouseEvent& e) override
    {
        if (!dragging) return;
        finish();
        hover = getLocalBounds().toFloat().contains(e.position) ? nearest(e.position.x) : -1;
        repaint();
    }
    void mouseDoubleClick(const MouseEvent& e) override
    {
        if (!e.mods.isLeftButtonDown()) return;
        const int i = nearest(e.position.x);
        if (e.position.getDistanceFrom(point(i))>10) return;
        select(i);
        setGain(0);
    }
    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& w) override
    {
        if (dragging || w.deltaY==0 || e.mods.isAnyMouseButtonDown()) return;
        select(nearest(e.position.x));
        wheelGain(e,w);
    }
    void wheelGain(const MouseEvent& e, const MouseWheelDetails& w)
    {
        if (dragging || w.deltaY==0 || e.mods.isAnyMouseButtonDown()) return;
        const auto step = e.mods.isShiftDown() ? 0.1f : 0.5f;
        setGain(levels[selected]+((w.deltaY>0)!=w.isReversed ? step : -step));
    }
    bool keyPressed(const KeyPress& k) override
    {
        if (dragging) return false;
        hover = -1;
        const auto mods = k.getModifiers().getRawFlags();
        if (mods==ModifierKeys::commandModifier && k.isKeyCode('Z')) return stepHistory(false);
        if ((mods==ModifierKeys::commandModifier && k.isKeyCode('Y'))
            || (mods==(ModifierKeys::commandModifier|ModifierKeys::shiftModifier) && k.isKeyCode('Z')))
            return stepHistory(true);
        if (k==KeyPress::leftKey) select(selected-1);
        else if (k==KeyPress::rightKey) select(selected+1);
        else if (k==KeyPress::upKey) setGain(levels[selected]+0.1f);
        else if (k==KeyPress::downKey) setGain(levels[selected]-0.1f);
        else if (k==KeyPress::homeKey) setGain(0);
        else if (k==KeyPress::returnKey && onType) onType();
        else return false;
        return true;
    }

    void setGain(float db) { if (!dragging) { change(selected,db); finish(); } }
    void flatten()
    {
        if (dragging) return;
        for (int i=0; i<grid.size; ++i) change(i,0);
        finish();
    }
    bool canUndo() const { return cursor>0; }
    bool canRedo() const { return cursor<history.size(); }
    bool stepHistory(bool forward)
    {
        if (dragging || editing || !(forward ? canRedo() : canUndo())) return false;
        // Each entry holds the other end of a gesture. Swap before replay
        // so the same slot supplies the inverse operation.
        const auto index = forward ? cursor++ : --cursor;
        const auto target = std::exchange(history[index], levels);
        editing = true;
        for (int i=0; i<grid.size; ++i) change(i,target[i]);
        finish();
        changed();
        return true;
    }
    void visibilityChanged() override { if (!isShowing()) { finish(); hover=-1; } }
    void finish()
    {
        dragging = editing = false;
        for (int i=0; i<links.size(); ++i)
            if (touched[i])
            {
                touched[i] = false;
                links[i]->endGesture();
            }
    }

    GraphicBank grid = graphicBanks[0];
    int selected = 0;
    std::function<void()> onChange, onType;
private:
    void clearHistory() { history.clear(); cursor=0; }
    float dbAt(float y) const { return jlimit(-12.0f,12.0f,(plot().getCentreY()-y)*24/plot().getHeight()); }
    void change(int i,float db)
    {
        const float target = std::round(jlimit(-12.0f,12.0f,db)*10)/10;
        if (std::abs(levels[i]-target)<0.05f) return;
        if (!editing)
        {
            history.resize(cursor);
            if (history.size()==32) history.erase(history.begin());
            history.push_back(levels);
            cursor = history.size();
            editing = true;
        }
        // One continuous automation gesture per touched parameter per stroke.
        if (!touched[i]) { touched[i]=true; links[i]->beginGesture(); }
        const ScopedValueSetter<bool> guard(writing,true);
        links[i]->setValueAsPartOfGesture(target);
    }
    State& state;
    OwnedArray<ParameterAttachment> links;
    std::array<float,31> levels {}, hz {};
    std::vector<std::array<float,31>> history;
    size_t cursor = 0;
    std::array<bool,31> touched {};
    std::array<int,4> selections {5,8,13,17};
    int bank = 0, hover = -1;
    float startDb = 0, anchorY = 0;
    Point<float> strokeStart;
    bool painting = false;
    bool locked = false, fine = false, dragging = false, editing = false, writing = false, initialising = false;
};

struct GraphicValue final : NumericLabel
{
    explicit GraphicValue(GraphicPlot& plot) : NumericLabel(eq31), graph(plot) {}
    void mouseDown(const MouseEvent& e) override
    {
        if (e.mods.isLeftButtonDown() && !isBeingEdited())
        {
            moved = false;
            origin = e.position.y;
            graph.beginLevelDrag(origin,e.mods.isShiftDown());
        }
    }
    void mouseDrag(const MouseEvent& e) override
    {
        if (moved || std::abs(e.position.y-origin)>=3)
        {
            moved = true;
            graph.dragLevel(e.position.y);
        }
    }
    void mouseUp(const MouseEvent& e) override
    {
        graph.finish();
        graph.repaint();
        if (!moved) Label::mouseUp(e);
    }
    void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& wheel) override
    {
        if (!isBeingEdited()) graph.wheelGain(e,wheel);
    }
    GraphicPlot& graph;
    float origin = 0;
    bool moved = false;
};
}
