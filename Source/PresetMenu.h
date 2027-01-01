#pragma once
#include "Controls.h"
#include "PresetStore.h"

namespace viperhost::ui
{
struct PresetMenu final : Button
{
    static constexpr auto hint = "preset.menuHint";

    struct Library final : Component, ListBoxModel
    {
        using Operation = PresetStore::Operation;
        enum class View { browse, actions, saveAs, rename, copy, erase, replace, reset, unsaved };
        enum class Destination { none, preset, defaults };

        explicit Library(PresetMenu& owner) : menu(owner)
        {
            setComponentID("presetLibrary");
            setFocusContainerType(FocusContainerType::keyboardFocusContainer);
            for (auto* field : {&search,&name})
            {
                field->setFont(font(16));
                field->setIndents(10,8);
                field->setInputRestrictions(64);
                field->setColour(TextEditor::textColourId,ink);
                field->setColour(CaretComponent::caretColourId,ink);
                field->setColour(TextEditor::backgroundColourId,white);
                field->setColour(TextEditor::outlineColourId,rim);
                field->setColour(TextEditor::focusedOutlineColourId,purple);
                field->setColour(TextEditor::highlightColourId,solid(purple));
                field->setColour(TextEditor::highlightedTextColourId,white);
                field->onEscapeKey = [this]{ if (isVisible()) cancelAction(); };
                addChildComponent(field);
            }
            search.setComponentID("presetSearch");
            search.onTextChange = [this]{ if (search.isVisible() && isVisible()) filter(); };
            search.onReturnKey = [this]{ if (search.isVisible() && isVisible()) load(0); };
            name.setComponentID("presetName");
            name.onTextChange = [this]{ if (naming()) feedback({}); };
            name.onReturnKey = [this]{ if (isVisible() && naming()) submitName(); };

            auto button = [this](Action& b,const char* id,std::function<void()> fn)
            {
                addChildComponent(b);
                b.setComponentID(id);
                b.onClick = std::move(fn);
            };
            button(saveCurrent,"saveCurrent",[this]{ saveActive(); });
            button(saveAs,"saveAs",[this]{ beginName(View::saveAs); });
            button(resetAll,"resetAll",[this]{ request(Destination::defaults,{}); });
            button(cancel,"cancelPreset",[this]{ cancelAction(); });
            button(rename,"renamePreset",[this]{ beginName(View::rename); });
            button(copy,"copyPreset",[this]{ beginName(View::copy); });
            button(erase,"deletePreset",[this]{ show(View::erase); });
            button(discard,"discardChanges",[this]{ proceed(); });
            button(confirm,"confirmPreset",[this]
            {
                switch (view)
                {
                    case View::unsaved: saveActive(); break;
                    case View::replace: write(replacing,true); break;
                    case View::erase: manage(Operation::erase,{}); break;
                    case View::reset:
                        // Host automation can edit a parameter while this prompt is open.
                        menu.update();
                        if (menu.status.modified) show(View::unsaved);
                        else proceed();
                        break;
                    default: if (naming()) submitName(); break;
                }
            });
            list.setComponentID("presetList");
            list.setRowHeight(44);
            list.setColour(ListBox::backgroundColourId,white);
            list.setColour(ScrollBar::thumbColourId,wash(purple,0.45f));
            list.setModel(this);
            addChildComponent(list);
        }
        ~Library() override { list.setModel(nullptr); }

        void translateControls()
        {
            for (auto* b : {&saveCurrent,&saveAs,&resetAll,&rename,&copy,&erase,&discard})
                b->setTitle(tr(*this,b->getName()));
            name.setTitle(tr(*this,"preset.name"));
            search.setTitle(tr(*this,"preset.search"));
            for (auto* field : {&search,&name}) field->setTextToShowWhenEmpty(field->getTitle(),muted);
            list.setTitle(tr(*this,"preset.savedList"));
            cancel.setTitle(tr(*this,view==View::browse ? "action.close" : "action.cancel"));
            const auto action = view==View::erase ? "action.delete" : view==View::replace ? "action.replace"
                              : view==View::reset ? "action.reset" : view==View::rename ? "action.rename"
                              : view==View::copy ? "action.duplicate" : "action.save";
            confirm.setTitle(tr(*this,action));
            list.updateContent();
            repaint();
        }
        void open(int direction=0)
        {
            if (menu.finishEdits) menu.finishEdits();
            menu.update();
            quick = direction!=0;
            search.setText({},false);
            auto* panel = menu.getParentComponent();
            panel->addChildComponent(*this);
            setBounds(panel->getLocalBounds());
            store.refresh();
            if (quick && !store.entries.isEmpty())
                request(Destination::preset,store.neighbour(menu.status.name,direction));
            else
                browse();
        }
        void browse(const String& note={})
        {
            destination = Destination::none;
            source = target = replacing = {};
            quick = false;
            show(View::browse);
            filter();
            feedback(note);
        }
        void show(View nextView)
        {
            view = nextView;
            message.clear();
            for (auto* child : getChildren()) child->setVisible(false);
            const auto b = card().reduced(24,0);
            const int x = b.getX(), y = b.getY(), w = b.getWidth();
            auto place = [x,y](Component& c,int left,int top,int width,int height=40)
            {
                c.setBounds(x+left,y+top,width,height);
                c.setVisible(true);
            };
            if (view==View::browse)
            {
                place(cancel,w-82,14,82,36);
                place(saveCurrent,w-250,65,128);
                place(saveAs,w-114,65,114);
                place(search,0,122,w-170);
                place(resetAll,w-160,122,160);
                place(list,0,199,w,264);
            }
            else if (view==View::actions)
            {
                place(rename,0,144,116);
                place(copy,124,144,102);
                place(erase,234,144,102);
                place(cancel,w-112,144,112);
            }
            else
            {
                if (naming()) place(name,0,64,w);
                if (view==View::unsaved) place(discard,0,144,126);
                place(cancel,w-246,144,112);
                place(confirm,w-126,144,126);
            }
            translateControls();
            if (!isVisible())
            {
                setVisible(true);
                toFront(false);
                if (isShowing()) enterModalState(false);
            }
            if (isShowing())
            {
                if (naming()) { name.grabKeyboardFocus(); name.selectAll(); }
                else if (view==View::browse) search.grabKeyboardFocus();
                else cancel.grabKeyboardFocus();
            }
        }
        void close()
        {
            if (isCurrentlyModal()) exitModalState();
            setVisible(false);
            destination = Destination::none;
            if (menu.isShowing()) menu.grabKeyboardFocus();
        }
        void cancelAction()
        {
            if (view==View::browse || quick) return close();
            store.refresh();
            browse();
        }
        void mouseDown(const MouseEvent& e) override { if (!card().contains(e.getPosition())) cancelAction(); }
        bool keyPressed(const KeyPress& key) override
        {
            if (key==KeyPress::escapeKey) { cancelAction(); return true; }
            if (view==View::browse && key==KeyPress::downKey && search.hasKeyboardFocus(true) && !files.isEmpty())
            {
                list.grabKeyboardFocus();
                list.selectRow(0);
                return true;
            }
            return false;
        }
        void feedback(const String& text) { message = text; repaint(); }

        // All paths that replace the sound share this pending destination. It
        // survives naming/overwrite prompts. Failed writes cannot trigger it.
        void request(Destination nextDestination,File file)
        {
            menu.update();
            destination = nextDestination;
            target = file;
            if (menu.status.modified) return show(View::unsaved);
            if (destination==Destination::defaults) return show(View::reset);
            proceed();
        }
        void proceed()
        {
            if (destination==Destination::defaults)
            {
                menu.processor.restoreDefaults();
                menu.report("preset.defaultsRestored");
            }
            else if (destination==Destination::preset)
            {
                if (!menu.processor.loadPreset(target))
                {
                    store.refresh();
                    return browse("preset.loadFailed");
                }
                menu.report("preset.loaded");
            }
            close();
        }
        void saveActive()
        {
            menu.update();
            store.refresh();
            const auto active = store.current(menu.status.name);
            if (active==File()) return beginName(View::saveAs);
            write(active,false);
        }
        bool naming() const { return view==View::saveAs || view==View::rename || view==View::copy; }
        void beginName(View mode)
        {
            name.setText(mode==View::copy ? store.copyName(source) : mode==View::rename
                         ? source.getFileNameWithoutExtension() : menu.status.name,false);
            show(mode);
        }
        void submitName()
        {
            const auto title = name.getText().trim();
            if (!PresetStore::validName(title)) return feedback("preset.invalidName");
            if (view==View::rename || view==View::copy)
                return manage(view==View::rename ? Operation::rename : Operation::copy,title);
            const auto file = store.named(title);
            if (destination==Destination::preset && file==target)
                return feedback("preset.protectNext");
            write(file,false);
        }
        void write(File file,bool confirmed)
        {
            bool ask = false;
            const auto error = store.edit([&]() -> String
            {
                if (confirmed && PresetVersion::read(file)!=selectedVersion)
                    return "preset.changed";
                if (!confirmed && file.exists() && (view==View::saveAs || !menu.processor.isSavedVersion(file)))
                {
                    selectedVersion = PresetVersion::read(file);
                    ask = true;
                    return {};
                }
                if (store.directory.createDirectory().failed() || !menu.processor.savePreset(file))
                    return "preset.saveFailed";
                return {};
            });
            if (ask)
            {
                replacing = file;
                return show(View::replace);
            }
            if (error.isNotEmpty()) return feedback(error);
            menu.report("preset.saved");
            proceed();
        }
        void manage(Operation op,const String& title)
        {
            const auto error = store.manage(menu.processor,op,source,selectedVersion,title);
            if (error.isNotEmpty() && source.existsAsFile()) return feedback(error);
            menu.update();
            store.refresh();
            if (op!=Operation::erase) search.setText({},false);
            browse(error);
            const int row = files.indexOf(store.current(title));
            if (row>=0) list.selectRow(row);
        }

        void filter()
        {
            const auto query = search.getText().trim();
            files.clear();
            for (const auto& f : store.entries)
                if (query.isEmpty() || f.getFileNameWithoutExtension().containsIgnoreCase(query)) files.add(f);
            list.setVisible(!files.isEmpty() && view==View::browse);
            list.deselectAllRows();
            list.updateContent();
            if (!files.isEmpty()) list.scrollToEnsureRowIsOnscreen(0);
            feedback({});
        }
        void togglePin(File file)
        {
            const auto error = store.toggle(file);
            store.refresh();
            filter();
            const int row = files.indexOf(file);
            if (row>=0) list.selectRow(row);
            feedback(error);
        }
        void load(int row)
        {
            if (view==View::browse && isPositiveAndBelow(row,files.size()))
                request(Destination::preset,files[row]);
        }
        int getNumRows() override { return files.size(); }
        void listBoxItemClicked(int row,const MouseEvent&) override { load(row); }
        void returnKeyPressed(int row) override { load(row); }
        String getNameForRow(int row) override
        {
            return isPositiveAndBelow(row,files.size()) ? files[row].getFileNameWithoutExtension() : String();
        }
        String getTooltipForRow(int row) override { return getNameForRow(row); }
        MouseCursor getMouseCursorForRow(int) override { return MouseCursor::PointingHandCursor; }

        // Real child buttons keep the star and overflow menu out of the
        // ListBox click-to-load path, including at non-integer editor scales.
        struct Row final : Component
        {
            explicit Row(Library& owner) : library(owner)
            {
                setInterceptsMouseClicks(false,true);
                pin.setComponentID("pinPreset");
                more.setComponentID("presetActions");
                pin.onClick = [this]{ library.togglePin(file); };
                more.onClick = [this]
                {
                    library.source = file;
                    library.selectedVersion = PresetVersion::read(file);
                    library.show(View::actions);
                };
                addAndMakeVisible(pin);
                addAndMakeVisible(more);
            }
            void bind(const File& f)
            {
                file = f;
                const auto title = f.getFileNameWithoutExtension();
                const bool on = library.store.favourite(f);
                pin.setToggleState(on,dontSendNotification);
                pin.setTitle(tr(library,on ? "preset.unpin" : "preset.pin")+"  "+title);
                more.setTitle(tr(library,"preset.manage")+"  "+title);
                pin.setTooltip(pin.getTitle());
                more.setTooltip(more.getTitle());
            }
            void resized() override
            {
                pin.setBounds(2,2,42,getHeight()-4);
                more.setBounds(getWidth()-48,2,46,getHeight()-4);
            }
            Library& library;
            File file;
            Action pin {"preset.pin",[](Graphics& g,Box b,bool over,bool on)
            {
                Path p;
                p.addStar(b.getCentre(),5,5.0f,10.0f);
                const auto colour = on || over ? solid(peach) : muted;
                if (on) { g.setColour(colour); g.fillPath(p); }
                else line(g,p,colour,1.6f);
            }};
            Action more {"preset.manage",[](Graphics& g,Box b,bool over,bool)
            {
                if (over) { g.setColour(wash(purple,0.16f)); g.fillRoundedRectangle(b.reduced(3),9); }
                g.setColour(over ? solid(purple) : muted);
                for (int dx : {-7,0,7}) g.fillEllipse(b.getCentreX()+dx-2,b.getCentreY()-2,4,4);
            }};
        };
        Component* refreshComponentForRow(int row,bool,Component* previousRow) override
        {
            if (!isPositiveAndBelow(row,files.size()))
            {
                delete previousRow;
                return nullptr;
            }
            auto* item = previousRow ? static_cast<Row*>(previousRow) : new Row(*this);
            item->bind(files[row]);
            return item;
        }
        void paintListBoxItem(int row,Graphics& g,int w,int h,bool selected) override
        {
            if (!isPositiveAndBelow(row,files.size())) return;
            const auto title = getNameForRow(row);
            const bool active = title.equalsIgnoreCase(menu.status.name);
            const Box b(0,0,(float)w,(float)h);
            g.setColour(wash(purple,selected ? 0.16f : active ? 0.10f : 0.045f));
            g.fillRoundedRectangle(b.reduced(1,2),10);
            label(g,title,b.withTrimmedLeft(48).withTrimmedRight(active ? 138 : 54),15,
                  active ? accentText(purple) : ink,true,Justification::centredLeft);
            if (active)
            {
                const auto tag = b.withSizeKeepingCentre(78,26).withRight(b.getRight()-52);
                g.setColour(wash(purple,0.20f));
                g.fillRoundedRectangle(tag,9);
                label(g,tr(*this,"preset.current"),tag,13,accentText(purple),true);
            }
        }

        Rectangle<int> card() const
        {
            return view==View::browse ? getLocalBounds().withSizeKeepingCentre(592,512)
                                     : getLocalBounds().withSizeKeepingCentre(520,208);
        }
        String heading() const
        {
            switch (view)
            {
                case View::browse: return "preset.title";
                case View::actions: return "preset.manage";
                case View::saveAs: return "preset.saveAs";
                case View::rename: return "action.rename";
                case View::copy: return "action.duplicate";
                case View::erase: return "preset.deleteConfirm";
                case View::replace: return "preset.replaceConfirm";
                case View::reset: return "preset.resetConfirm";
                case View::unsaved: return "preset.unsavedConfirm";
            }
            return {};
        }
        void paint(Graphics& g) override
        {
            g.fillAll(ink.withAlpha(0.32f));
            auto b = card().toFloat();
            plate(g,b,19);
            b = b.reduced(24,0);
            const auto x = b.getX(), y = b.getY(), w = b.getWidth();
            const auto left = Justification::centredLeft;
            label(g,tr(*this,heading()),{x,y+12,w-90,40},20,ink,true,left);
            if (view==View::browse)
            {
                label(g,tr(*this,"preset.current"),{x,y+54,w-264,23},13,muted,false,left);
                label(g,menu.displayName(),{x,y+77,w-264,30},16,accentText(purple),true,left);
                label(g,tr(*this,"preset.savedList")+"   "+String(files.size()),{x,y+167,w,30},14,muted,true,left);
                if (files.isEmpty())
                    label(g,tr(*this,store.entries.isEmpty() ? "preset.empty" : "preset.noMatch"),
                          {x,y+199,w,264},15,muted);
                label(g,tr(*this,message.isNotEmpty() ? message : String("preset.listHint")),
                      {x,y+468,w,30},13.5f,message.isEmpty() ? muted : accentText(pink),false,left);
                return;
            }
            if (!naming())
            {
                String detail = source.getFileNameWithoutExtension();
                if (view==View::replace) detail = replacing.getFileNameWithoutExtension();
                if (view==View::unsaved) detail = menu.displayName();
                if (view==View::reset) detail = tr(*this,"preset.resetDetail");
                label(g,detail,{x,y+54,w,36},16,accentText(purple),true,left);
            }
            String note = tr(*this,message);
            if (message.isEmpty() && view==View::unsaved)
                note = destination==Destination::defaults ? tr(*this,"preset.resetDetail")
                     : tr(*this,"preset.loadNext")+"   "+target.getFileNameWithoutExtension();
            if (message.isEmpty() && view==View::erase) note = tr(*this,"preset.deleteDetail");
            label(g,note,{x,y+105,w,34},14,message.isEmpty() ? muted : accentText(pink),false,left);
        }

        PresetMenu& menu;
        PresetStore store;
        View view = View::browse;
        Destination destination = Destination::none;
        bool quick = false;
        File source,target,replacing;
        PresetVersion selectedVersion;
        Array<File> files;
        String message;
        TextEditor search,name;
        Action saveCurrent {"preset.saveCurrent",smallButton(*this,"preset.saveCurrent",purple)};
        Action saveAs {"preset.saveAs",[this](Graphics& g,Box b,bool over,bool)
        {
            filledButton(g,b.reduced(1),10,purple,over);
            label(g,saveAs.getTitle(),b,14,white,true);
        }};
        Action resetAll {"preset.restoreDefaults",smallButton(*this,"preset.restoreDefaults",pink)};
        Action rename {"action.rename",smallButton(*this,"action.rename",purple)};
        Action copy {"action.duplicate",smallButton(*this,"action.duplicate",purple)};
        Action erase {"action.delete",smallButton(*this,"action.delete",pink)};
        Action discard {"action.discard",smallButton(*this,"action.discard",pink)};
        Action cancel {"action.cancel",[this](Graphics& g,Box b,bool over,bool)
        {
            g.setColour(wash(muted,over ? 0.18f : 0.09f));
            g.fillRoundedRectangle(b.reduced(1),9);
            label(g,cancel.getTitle(),b,14,ink,true);
        }};
        Action confirm {"action.save",[this](Graphics& g,Box b,bool over,bool)
        {
            filledButton(g,b.reduced(1),10,view==View::erase || view==View::replace ? pink : purple,over);
            label(g,confirm.getTitle(),b,14,white,true);
        }};
        ListBox list;
    };

    explicit PresetMenu(Processor& p) : Button("preset.title"), processor(p), library(*this)
    {
        setComponentID("presets");
        setMouseCursor(MouseCursor::PointingHandCursor);
        onClick = [this]{ library.open(); };
        back.setComponentID("previousPreset");
        forward.setComponentID("nextPreset");
        back.onClick = [this]{ library.open(-1); };
        forward.onClick = [this]{ library.open(1); };
        addAndMakeVisible(back);
        addAndMakeVisible(forward);
    }
    void resized() override
    {
        back.setBounds(1,2,32,getHeight()-4);
        forward.setBounds(getWidth()-33,2,32,getHeight()-4);
    }
    String displayName() const
    {
        const auto current = status.name.isEmpty() ? tr(*this,"preset.untitled") : status.name;
        return current+(status.modified ? " *" : "");
    }
    void update(bool force=false)
    {
        const auto state = processor.presetStatus();
        if (!force && state.name==status.name && state.modified==status.modified) return;
        status = state;
        setTitle(tr(*this,"preset.title")+"  "+displayName());
        setTooltip(displayName()+"\n"+tr(*this,hint));
        if (library.isVisible()) library.repaint();
        repaint();
    }
    void translateControl()
    {
        for (auto* arrow : {&back,&forward})
        {
            arrow->setTitle(tr(*this,arrow->getName()));
            arrow->setTooltip(arrow->getTitle());
        }
        if (library.isVisible()) library.translateControls();
        update(true);
    }
    void paintButton(Graphics& g,bool over,bool downNow) override
    {
        auto b = getLocalBounds().toFloat().translated(0,downNow ? 1.0f : 0.0f);
        const bool hot = over || hasKeyboardFocus(false);
        plate(g,b.reduced(1.5f),13,hot ? wash(purple,0.09f) : white,hot ? purple : rim,0);
        b.reduce(33,0);
        g.setColour(rim);
        for (float x : {b.getX(),b.getRight()}) g.fillRect(x,b.getCentreY()-10,1.0f,20.0f);
        b.reduce(5,0);
        if (status.modified)
            label(g,"*",b.removeFromRight(13).translated(0,3),18,accentText(pink),true);
        const auto title = status.name.isEmpty() ? tr(*this,status.modified ? "preset.untitled" : "preset.title") : status.name;
        label(g,title,b,15,ink,true);
    }
    static Action::Painter arrowPainter(Icon glyph)
    {
        return [glyph](Graphics& g,Box b,bool over,bool)
        {
            if (over) { g.setColour(wash(purple)); g.fillRoundedRectangle(b.reduced(1),10); }
            icon(g,glyph,b.withSizeKeepingCentre(18,18),solid(purple));
        };
    }
    String notice() const
    {
        if (Time::getMillisecondCounterHiRes()>=showUntil) return {};
        return tr(*this,message)+(reportedName.isEmpty() ? String() : "   ·   "+reportedName);
    }
    void report(const String& text)
    {
        update();
        reportedName = status.name;
        message = text;
        showUntil = Time::getMillisecondCounterHiRes()+3200;
    }

    Processor& processor;
    Processor::PresetStatus status;
    Library library;
    Action back {"preset.previous",arrowPainter(previous)};
    Action forward {"preset.next",arrowPainter(next)};
    std::function<void()> finishEdits;
    String message, reportedName;
    double showUntil = 0;
};
}
