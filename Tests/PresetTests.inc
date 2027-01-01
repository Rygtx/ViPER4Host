// A fresh JUCE parameter can differ from the snapped value by a float ULP
// (e.g. 119.999992 Hz versus 120 Hz). Compare the actual control steps.
bool atDefaults(Processor& fx)
{
    const auto values = fx.readValues();
    for (int i=0; i<numKeys; ++i)
    {
        const auto& range = fx.state.getParameter(defs[i].id)->getNormalisableRange();
        if (range.snapToLegalValue(values[i])!=range.snapToLegalValue(defs[i].initial)) return false;
    }
    return true;
}

// File presets transfer the complete sound between instances without transferring editor preferences.
void presetTests()
{
    struct Host final : AudioProcessorListener
    {
        void audioProcessorParameterChanged(AudioProcessor*,int,float) override {}
        void audioProcessorChanged(AudioProcessor*,const ChangeDetails& change) override
        {
            if (change.nonParameterStateChanged) ++recalls;
        }
        int recalls = 0;
    } host;
    Processor source, target;
    TemporaryFile preset(u8" 耳机.v4hpreset"), profile(".vdc");
    const auto& file = preset.getFile();
    source.language.store(2);
    target.language.store(1);
    check(source.savePreset(file) && target.loadPreset(file),"Fresh instance preset");
    check(source.isSavedVersion(file) && target.isSavedVersion(file)
          && target.presetStatus().name==file.getFileNameWithoutExtension() && !target.presetStatus().modified,
          "Clean preset or file identity missing");
    for (auto* p : source.getParameters()) p->setValueNotifyingHost(1.0f);
    check(source.presetStatus().modified,"Host automation was not tracked");
    check(source.savePreset(file),"Save preset at a Unicode path");
    const auto xml = parseXML(file);
    check(xml && xml->getNumChildElements()==numKeys && !xml->hasAttribute("editorLanguage")
          && !xml->hasAttribute("presetName") && !xml->hasAttribute("presetBaseline") && !target.isSavedVersion(file),
          "Preset should only contain the complete sound");
    check(target.loadPreset(file) && target.readValues()==source.readValues() && target.language.load()==1,
          "Cross-instance preset recall changed parameters or language");

    defaults(source.state);
    source.prepareToPlay(48000,256);
    target.prepareToPlay(48000,256);
    AudioBuffer<float> ir(1,32);
    ir.clear();
    ir.setSample(0,0,0.5f);
    loadImpulse(source,ir);
    check(profile.getFile().replaceWithText("SR_44100:0.25,0,0,0,0\nSR_48000:0.5,0,0,0,0")
          && source.correction.load(ddcOn,profile.getFile()) && profile.getFile().deleteFile(),
          "Preset profile fixture");
    setValue(source.state,irOn,1);
    setValue(source.state,ddcOn,1);
    setValue(source.state,irCross,100);
    setValue(source.state,output,-6);
    const auto expected = probe(source,1024);
    source.auditionDry.store(true);
    check(source.savePreset(file) && target.loadPreset(file),"Overwrite and reload preset");
    check(!target.auditionDry.load() && target.language.load()==1 && source.readValues()==target.readValues()
          && target.correction.info(irOn).name==source.correction.info(irOn).name
          && target.correction.info(ddcOn).name==profile.getFile().getFileName()
          && difference(expected,probe(target,1024))<1.0e-6f,"Preset failed to reproduce audio with embedded files");

    const auto originalProfile = "SR_44100:0.25,0,0,0,0\nSR_48000:0.5,0,0,0,0";
    const auto alteredProfile = "SR_44100:0.75,0,0,0,0\nSR_48000:0.5,0,0,0,0";
    check(!target.presetStatus().modified && profile.getFile().replaceWithText(alteredProfile)
          && target.correction.load(ddcOn,profile.getFile()) && target.presetStatus().modified,
          "Different correction content under the same name was missed");
    check(profile.getFile().replaceWithText(originalProfile) && target.correction.load(ddcOn,profile.getFile())
          && !target.presetStatus().modified,"Restored profile still marked dirty");
    target.correction.clear(irOn);
    check(target.presetStatus().modified && target.loadPreset(file) && !target.presetStatus().modified,
          "Removing or restoring an impulse did not update preset status");
    setValue(target.state,output,-8);
    MemoryBlock project;
    target.getStateInformation(project);
    target.auditionDry.store(true);
    target.restoreDefaults();
    check(atDefaults(target) && target.language.load()==1 && !target.auditionDry.load()
          && target.correction.info(irOn).name.isEmpty() && target.correction.info(ddcOn).name.isEmpty()
          && target.presetStatus().name.isEmpty() && !target.presetStatus().modified,
          "Default reset missed parameters or corrections, changed language or kept preset state");
    target.setStateInformation(project.getData(),(int)project.getSize());
    check(target.presetStatus().name==file.getFileNameWithoutExtension() && target.presetStatus().modified
          && !target.isSavedVersion(file),"Project lost preset edits or trusted a file on disk");
    setValue(target.state,output,-6);
    check(!target.presetStatus().modified && target.readValues()==source.readValues(),
          "Reverting after host recall did not clear the marker");

    auto broken = parseXML(file);
    check(broken!=nullptr,"Read preset for validation checks");
    const auto previous = target.readValues();
    const auto revision = target.correction.revision.load();
    target.addListener(&host);
    const auto reject = [&]
    {
        check(!target.loadPreset(file) && target.readValues()==previous && target.language.load()==1
              && target.correction.revision.load()==revision && host.recalls==0 && !target.presetStatus().modified
              && target.presetStatus().name==file.getFileNameWithoutExtension(),"Invalid preset changed live settings");
    };
    const auto originalText = file.loadFileAsString();
    check(file.replaceWithText(originalText+originalText),"Two roots fixture");
    reject();
    broken->setAttribute("editorLanguage",2);
    broken->getChildByAttribute("id","output")->setAttribute("value",-12);
    const auto profileData = broken->getStringAttribute("ddcOnData");
    broken->setAttribute("ddcOnData","invalid!");
    check(broken->writeTo(file),"Broken profile fixture");
    reject();
    broken->setAttribute("ddcOnData",profileData);
    broken->setAttribute("parameterVersion","3x");
    check(broken->writeTo(file),"Broken version fixture");
    reject();
    broken->setAttribute("parameterVersion",3);
    broken->getChildByAttribute("id","eqBands")->setAttribute("value",9);
    check(broken->writeTo(file),"Broken parameter fixture");
    reject();
    check(file.replaceWithText("<ViPER4Host"),"Truncated preset fixture");
    reject();
    {
        FileOutputStream out(file);
        check(out.setPosition(8*1024*1024) && out.writeByte(0),"Oversized preset fixture");
    }
    reject();
    check(file.deleteFile(),"Remove preset fixture");
    reject();
    check(!source.savePreset(file.getParentDirectory()),"Saved over a directory");
    check(difference(expected,probe(target,1024))<1.0e-6f,"Rejected preset changed correction audio");
    source.correction.clear(irOn);
    source.correction.clear(ddcOn);
    check(source.savePreset(file) && target.loadPreset(file) && target.correction.info(irOn).name.isEmpty()
          && target.correction.info(ddcOn).name.isEmpty() && host.recalls==1,
          "Preset without files retained previous corrections or missed the host notification");
    target.removeListener(&host);
    std::cout << "Preset overwrite, cross-instance recall, embedded audio and invalid files passed" << std::endl;
}

void presetEditorTests(bool screenshots,bool nativeWindow=false)
{
    using Library = ui::PresetMenu::Library;
    using View = Library::View;
    TemporaryFile folder;
    struct Cleanup
    {
        File directory;
        ~Cleanup() { directory.deleteRecursively(); }
    } cleanup {folder.getFile()};
    Processor fx;
    fx.prepareToPlay(48000,512);
    std::unique_ptr<AudioProcessorEditor> editor(fx.createEditorIfNeeded());
    if (nativeWindow)
    {
        editor->setName("ViPER4Host - Preset test");
        editor->addToDesktop(ComponentPeer::windowIsTemporary);
    }
    editor->setVisible(true);
    auto& menu = *dynamic_cast<ui::PresetMenu*>(find(*editor,"presets"));
    auto& library = menu.library;
    auto& store = library.store;
    store.directory = folder.getFile();
    auto& language = *dynamic_cast<ComboBox*>(find(*editor,"language"));
    auto expect = [&](View v,const String& what)
    {
        check(library.isVisible() && library.view==v,what+" (view "+String((int)library.view)+", "+library.message+")");
        if (nativeWindow) check(library.isCurrentlyModal() && library.isShowing(),"Preset layer not modal");
    };
    auto accessible = [&](Component& c)
    {
        const auto point = editor->getLocalPoint(&c,c.getLocalBounds().getCentre());
        const auto* hit = editor->getComponentAt(point);
        check(hit==&c,"Preset control obscured "+c.getComponentID()+" at "+String(editor->getWidth())
              +" by "+(hit ? hit->getComponentID() : String("none")));
    };
    auto fits = [&](String title,float size,int width)
    {
        check(GlyphArrangement::getStringWidth(style::font(size,true),title)<=width+0.5f,
              "Clipped preset control: "+title+" / "+String(width));
    };
    auto row = [&](int index) -> Library::Row&
    {
        auto* c = dynamic_cast<Library::Row*>(library.list.getComponentForRowNumber(index));
        check(c && c->file==library.files[index],"Missing or stale preset row "+String(index));
        return *c;
    };
    auto search = [&](String text)
    {
        library.search.setText(text,false);
        library.search.onTextChange();
    };
    auto enter = [&](String text)
    {
        library.name.setText(text,false);
        library.name.onReturnKey();
    };
    auto clickRow = [&](int index)
    {
        const auto centre = library.list.getLocalPoint(&row(index),row(index).getLocalBounds().getCentre());
        auto* body = library.list.getComponentAt(centre);
        check(body && body!=&row(index).pin && body!=&row(index).more,"Row is not clickable");
        const auto xy = body->getLocalPoint(&library.list,centre).toFloat();
        Component::SafePointer<Component> clicked(body);
        body->mouseDown(pointerAt(*body,xy));
        if (clicked) body->mouseUp(pointerAt(*body,xy,0));
    };

    menu.forward.onClick();
    expect(View::browse,"Quick switch in empty library");
    check(library.getNumRows()==0 && !store.directory.exists(),"Empty preset library");
    library.saveCurrent.onClick();
    expect(View::saveAs,"Unnamed Save current did not ask for a name");
    for (const String invalid : {"   ","../bad","test:bad","name.","CON","com1.wav","AUX.txt"})
    {
        enter(invalid);
        check(library.message.isNotEmpty() && !store.directory.exists(),"Invalid preset name "+invalid);
    }
    library.name.onEscapeKey();
    expect(View::browse,"Escape from naming");
    library.search.onEscapeKey();
    setValue(fx.state,output,-9);
    setValue(fx.state,bassOn,1);
    const auto sound = fx.readValues();
    menu.onClick();
    check(menu.status.modified && menu.status.name.isEmpty() && menu.getTitle().endsWithChar('*'),"Untitled edits");
    library.saveAs.onClick();
    const String first = u8"耳机";
    enter(first);
    check(!library.isVisible() && menu.notice().contains(first) && !menu.status.modified,"Save by name");
    const auto firstFile = store.named(first);
    const auto firstData = firstFile.loadFileAsString();
    setValue(fx.state,output,-5);
    previewAudio(fx);
    check(menu.status.modified && menu.status.name==first && menu.getTitle().endsWithChar('*'),
          "Timer did not update current preset name or dirty marker");
    setValue(fx.state,output,-9);
    previewAudio(fx);
    check(!menu.status.modified && !menu.getTitle().endsWithChar('*'),"Revert should clear the marker");

    defaults(fx.state);
    menu.onClick();
    check(library.getNumRows()==1 && library.getNameForRow(0)==first,"Saved preset missing");
    library.saveAs.onClick();
    enter(first);
    expect(View::replace,"Same name did not require confirmation");
    library.cancel.onClick();
    expect(View::browse,"Cancel overwrite");
    const auto beforeLoad = fx.readValues();
    clickRow(0);
    expect(View::unsaved,"Mouse load skipped unsaved changes");
    library.cancel.onClick();
    check(fx.readValues()==beforeLoad && firstFile.loadFileAsString()==firstData,"Cancellation modified sound or disk");
    clickRow(0);
    expect(View::unsaved,"Second mouse load");
    library.discard.onClick();
    check(fx.readValues()==sound && !library.isVisible() && !menu.status.modified
          && dynamic_cast<Button*>(find(*editor,"bassOn"))->getToggleState()
          && dynamic_cast<Button*>(find(*editor,"tab0"))->getToggleState(),"Discard and reload by mouse");

    setValue(fx.state,output,-5);
    menu.onClick();
    library.saveAs.onClick();
    enter(first);
    library.confirm.onClick();
    check(!library.isVisible() && !menu.status.modified && firstFile.loadFileAsString()!=firstData,"Confirmed overwrite");
    const auto replacement = fx.readValues();
    menu.onClick();
    const String studio = "Studio #1";
    library.saveAs.onClick();
    enter(studio);
    setValue(fx.state,output,-4);
    menu.onClick();
    library.saveCurrent.onClick();
    const auto studioSound = fx.readValues();
    check(!library.isVisible() && menu.status.name==studio && !menu.status.modified,"Direct Save current");

    menu.onClick();
    search("no such name");
    check(library.getNumRows()==0 && !library.list.isVisible(),"No matches");
    search("  STudIO  ");
    check(library.getNumRows()==1 && library.getNameForRow(0)==studio,"Case-insensitive search");
    row(0).pin.onClick();
    check(store.favourite(store.named(studio)) && library.getNumRows()==1 && fx.readValues()==studioSound,
          "Pin changed sound or lost filter");
    search({});
    const int firstIndex = library.files.indexOf(firstFile);
    row(firstIndex).pin.onClick();
    row(library.files.indexOf(store.named(studio))).pin.onClick();
    check(library.files[0]==firstFile && !store.favourite(store.named(studio)),"Unpin or favourites first");
    row(0).more.onClick();
    expect(View::actions,"Overflow button loaded a preset");
    library.copy.onClick();
    expect(View::copy,"Copy dialog");
    check(library.name.getText()==first+" (2)","Copy name suggestion");
    enter(studio);
    check(library.message.isNotEmpty() && library.view==View::copy,"Copy silently overwrote existing preset");
    const String clone = u8"夜间 · Night";
    enter(clone);
    check(store.named(clone).loadFileAsString()==firstFile.loadFileAsString()
          && !store.favourite(store.named(clone)) && menu.status.name==studio && fx.readValues()==studioSound,
          "Duplicate did not copy on-disk sound or changed current sound");
    row(0).more.onClick();
    library.rename.onClick();
    enter(studio);
    check(library.message.isNotEmpty() && library.view==View::rename && firstFile.exists(),"Rename overwrote another entry");
    const String renamed = u8"耳机 · Headphones";
    enter(renamed);
    check(!firstFile.exists() && library.getNameForRow(0)==renamed && store.favourite(store.named(renamed)),
          "Rename lost favourite or stale list");
    search(u8"夜间");
    library.search.onReturnKey();
    check(!library.isVisible() && menu.status.name==clone && fx.readValues()==replacement,"Search Enter or saved copy");
    const String current = u8"夜间模式";
    setValue(fx.state,output,-3);
    const auto revised = fx.readValues();
    menu.onClick();
    row(library.files.indexOf(store.named(clone))).more.onClick();
    library.rename.onClick();
    enter(current);
    check(menu.status.name==current && menu.status.modified && fx.readValues()==revised,"Renaming lost edits or baseline");
    library.cancel.onClick();
    menu.forward.onClick();
    expect(View::unsaved,"Next skipped changes");
    const auto nextFile = library.target;
    library.cancel.onClick();
    check(!library.isVisible() && fx.readValues()==revised && menu.status.name==current,"Quick-switch cancel");
    menu.forward.onClick();
    library.confirm.onClick();
    check(!library.isVisible() && menu.status.name==nextFile.getFileNameWithoutExtension() && !menu.status.modified,
          "Save before quick switch");
    menu.back.onClick();
    check(!library.isVisible() && menu.status.name==current && fx.readValues()==revised,"Quick switch did not save edits");
    menu.onClick();
    library.list.selectRow(0);
    check(library.list.keyPressed(KeyPress(KeyPress::returnKey)) && menu.status.name==renamed,"List Enter");
    menu.back.onClick();
    check(menu.status.name==store.entries.getLast().getFileNameWithoutExtension(),"Wrap back");
    menu.forward.onClick();
    check(menu.status.name==renamed && fx.readValues()==replacement,"Wrap forward to favourite");

    // Keep the native and off-screen layouts identical. Check every interactive
    // region at each scale in addition to rendering the documentation images.
    for (int lang : {2,3,1})
    {
        language.setSelectedId(lang,sendNotificationSync);
        menu.onClick();
        expect(View::browse,"Open library");
        check(library.getNumRows()==3 && library.saveCurrent.getTitle()==style::tr(library,"preset.saveCurrent")
              && library.search.getTitle()==style::tr(library,"preset.search") && !menu.status.modified,
              "Translation, refresh or dirty on changing language");
        for (int w : {798,1064,1596})
        {
            editor->setSize(w,w*680/1064);
            for (auto* b : {&library.saveCurrent,&library.saveAs,&library.cancel,&library.resetAll,&row(0).pin,&row(0).more})
            {
                accessible(*b);
                if (b!=&row(0).pin && b!=&row(0).more) fits(b->getTitle(),14,b->getWidth()-6);
            }
            if (screenshots) snapshot(*editor,"presets-"+String(lang)+"-"+String(w)+".png");
            row(0).more.onClick();
            for (auto* b : {&library.rename,&library.copy,&library.erase,&library.cancel})
            {
                accessible(*b);
                fits(b->getTitle(),14,b->getWidth()-6);
            }
            if (screenshots && w==1064) snapshot(*editor,"manage-"+String(lang)+".png");
            library.erase.onClick();
            expect(View::erase,"Delete confirmation");
            accessible(library.confirm);
            accessible(library.cancel);
            library.cancel.onClick();
            check(store.named(renamed).exists() && menu.status.name==renamed,"Delete before confirmation");
            library.saveAs.onClick();
            expect(View::saveAs,"Naming screen");
            accessible(library.confirm);
            if (screenshots && w==1064) snapshot(*editor,"save-as-"+String(lang)+".png");
            library.cancel.onClick();
            setValue(fx.state,output,-7);
            library.resetAll.onClick();
            expect(View::unsaved,"Unsaved reset");
            for (auto* b : {&library.confirm,&library.cancel,&library.discard})
            {
                accessible(*b);
                fits(b->getTitle(),14,b->getWidth()-6);
            }
            if (screenshots && w==1064) snapshot(*editor,"unsaved-"+String(lang)+".png");
            library.cancel.onClick();
            check(fx.readValues()[output]==-7,"Cancelled reset changed sound");
            setValue(fx.state,output,-5);
            menu.update();
        }
        library.cancel.onClick();
    }
    editor->setSize(1064,680);
    menu.onClick();
    library.resetAll.onClick();
    expect(View::reset,"Clean reset did not ask for confirmation");
    setValue(fx.state,output,-7);
    library.confirm.onClick();
    expect(View::unsaved,"Host edit during reset prompt was lost");
    library.cancel.onClick();
    check(fx.readValues()[output]==-7,"Reset ignored changes made while confirming");
    setValue(fx.state,output,-5);
    library.resetAll.onClick();
    expect(View::reset,"Reverting during reset left a dirty marker");
    library.confirm.onClick();
    check(!library.isVisible() && atDefaults(fx) && menu.status.name.isEmpty() && !menu.status.modified,
          "Clean reset failed");
    setValue(fx.state,output,-10);
    const auto unnamed = fx.readValues();
    menu.forward.onClick();
    expect(View::unsaved,"Untitled edits not protected");
    library.confirm.onClick();
    expect(View::saveAs,"Unnamed switch needs a name");
    enter(renamed);
    check(library.message.isNotEmpty() && library.view==View::saveAs,"Allowed saving over the pending destination");
    library.cancel.onClick();
    check(!library.isVisible() && fx.readValues()==unnamed,"Cancel unnamed switch");
    menu.onClick();
    library.load(0);
    library.confirm.onClick();
    const String safe = u8"通勤";
    enter(safe);
    check(menu.status.name==renamed && fx.readValues()==replacement && !library.isVisible(),"Name and continue to load");
    menu.onClick();
    library.load(library.files.indexOf(store.named(safe)));
    check(fx.readValues()==unnamed,"Unnamed edits were not saved");
    setValue(fx.state,output,-11);
    const auto savedBeforeReset = fx.readValues();
    menu.onClick();
    library.resetAll.onClick();
    library.confirm.onClick();
    check(!library.isVisible() && atDefaults(fx) && !menu.status.modified,"Save then reset");
    menu.onClick();
    library.load(library.files.indexOf(store.named(safe)));
    check(fx.readValues()==savedBeforeReset,"Reset lost saved changes");
    setValue(fx.state,output,-12);
    menu.onClick();
    row(library.files.indexOf(store.named(safe))).more.onClick();
    library.erase.onClick();
    library.confirm.onClick();
    check(menu.status.modified && menu.status.name.isEmpty() && fx.readValues()[output]==-12 && !store.named(safe).exists(),
          "Deleting current file lost edits, name still attached, or file remains");
    library.resetAll.onClick();
    library.discard.onClick();
    check(atDefaults(fx) && !menu.status.modified,"Discard and reset");

    Processor other;
    std::unique_ptr<AudioProcessorEditor> second(other.createEditorIfNeeded());
    auto& peer = *dynamic_cast<ui::PresetMenu*>(find(*second,"presets"));
    auto& shared = peer.library;
    shared.store.directory = folder.getFile();
    peer.onClick();
    check(shared.getNumRows()==3 && shared.getNameForRow(0)==renamed && shared.store.favourite(shared.files[0]),
          "Shared files or favourites");
    shared.returnKeyPressed(0);
    check(other.readValues()==replacement,"Cross-instance keyboard recall");
    menu.forward.onClick();
    setValue(other.state,output,-1);
    peer.onClick();
    shared.saveCurrent.onClick();
    setValue(fx.state,output,-12);
    const auto unsaved = fx.readValues();
    menu.forward.onClick();
    library.confirm.onClick();
    expect(View::replace,"Stale instance silently overwrote newer changes");
    setValue(other.state,output,-2);
    peer.onClick();
    shared.saveCurrent.onClick();
    const auto newer = store.named(renamed).loadFileAsString();
    library.confirm.onClick();
    check(library.message.isNotEmpty() && store.named(renamed).loadFileAsString()==newer
          && fx.readValues()==unsaved && menu.status.modified,"Stale confirmation overwrote a newer save");
    library.cancel.onClick();
    check(!library.isVisible() && fx.readValues()==unsaved && menu.status.modified,"Cancel stale overwrite");
    menu.onClick();
    row(0).more.onClick();
    library.erase.onClick();
    setValue(other.state,output,-1);
    peer.onClick();
    shared.saveCurrent.onClick();
    library.confirm.onClick();
    check(library.message.isNotEmpty() && store.named(renamed).existsAsFile() && fx.readValues()==unsaved,
          "Stale deletion removed another instance's save");
    library.cancel.onClick();
    library.load(0);
    library.discard.onClick();
    check(fx.readValues()==other.readValues(),"External edit was not loaded");
    setValue(fx.state,output,-13);
    menu.onClick();
    const auto corrupt = store.named(studio);
    check(corrupt.replaceWithText("invalid"),"Invalid preset fixture");
    library.load(library.files.indexOf(corrupt));
    library.discard.onClick();
    check(library.isVisible() && library.message.isNotEmpty() && fx.readValues()[output]==-13
          && menu.status.modified && menu.status.name==renamed,"Invalid load discarded edits or name");
    library.cancel.onClick();

    // Exercise recycled rows and pending prompts after filtering a long list.
    const auto longName = String::repeatedString("Long",16);
    for (int n=1;n<=14;++n)
        check(store.named(renamed).copyFileTo(store.named("Test "+String(n))),"Create scrolling fixture");
    check(store.named(renamed).copyFileTo(store.named(longName)),"Create long name fixture");
    menu.onClick();
    search("Test ");
    check(library.getNumRows()==14 && library.getNameForRow(1)=="Test 2"
          && library.getNameForRow(9)=="Test 10","Natural sort while searching");
    library.list.selectRow(13);
    accessible(row(13).pin);
    row(13).pin.onClick();
    check(library.getNameForRow(0)=="Test 14" && row(0).pin.getToggleState()
          && fx.readValues()[output]==-13,"Scrolled pin selected the wrong file or loaded audio");
    row(0).pin.onClick();
    search(longName);
    row(0).more.onClick();
    library.copy.onClick();
    check(library.name.getText().length()==64 && library.name.getText().endsWith(" (2)"),"Long copy suggestion");
    library.cancel.onClick();
    library.cancel.onClick();
    // Mirror JUCE's wrappers, which detach the active editor before deletion.
    fx.editorBeingDeleted(editor.get());
    editor.reset();
    editor.reset(fx.createEditorIfNeeded());
    check(editor!=nullptr && fx.getActiveEditor()==editor.get(),"Could not recreate the editor");
    if (nativeWindow) editor->addToDesktop(ComponentPeer::windowIsTemporary);
    editor->setVisible(true);
    auto& reopened = *dynamic_cast<ui::PresetMenu*>(find(*editor,"presets"));
    auto& again = reopened.library;
    again.store.directory = folder.getFile();
    check(reopened.status.name==renamed && reopened.status.modified,"Closing editor forgot current preset or edits");
    setValue(fx.state,output,-1);
    reopened.update();
    check(!reopened.status.modified,"Reopen forgot baseline");
    reopened.onClick();
    auto* favouriteRow = dynamic_cast<Library::Row*>(again.list.getComponentForRowNumber(0));
    check(favouriteRow && favouriteRow->pin.getToggleState(),"Reopen forgot favourites");
    favouriteRow->more.onClick();
    again.erase.onClick();
    again.confirm.onClick();
    check(!again.store.favourite(again.store.named(renamed)) && !again.store.named(renamed).exists()
          && reopened.status.name.isEmpty() && reopened.status.modified,"Delete did not detach current preset or favourite");
    again.cancel.onClick();

    // Make a file stand in for a directory. Failed writes must never continue
    // to the originally requested reset, even when the user retries.
    again.store.directory = corrupt;
    reopened.onClick();
    again.resetAll.onClick();
    again.confirm.onClick();
    again.name.setText("SaveBeforeReset",false);
    again.confirm.onClick();
    check(again.message.isNotEmpty() && again.isVisible() && fx.readValues()[output]==-1 && reopened.status.modified,
          "Failed save continued to reset");
    again.cancel.onClick();
    again.cancel.onClick();

    // A save-before-load may itself need naming and overwrite confirmation.
    // Keep the original target across both prompts and all active UI bindings.
    for (auto* p : other.getParameters()) p->setValueNotifyingHost(0.73f);
    peer.onClick();
    shared.saveAs.onClick();
    shared.name.setText("Full sound",false);
    shared.confirm.onClick();
    const auto allParameters = other.readValues();
    const auto previousSound = fx.readValues();
    again.store.directory = folder.getFile();
    reopened.onClick();
    again.load(again.files.indexOf(again.store.named("Full sound")));
    check(again.view==View::unsaved,"Missing protection after failed save");
    again.confirm.onClick();
    check(again.view==View::saveAs,"Missing nested naming prompt");
    again.name.setText(studio,false);
    again.name.onReturnKey();
    check(again.view==View::replace && fx.readValues()==previousSound,"Premature change before confirmation");
    again.confirm.onClick();
    check(!again.isVisible() && reopened.status.name=="Full sound" && !reopened.status.modified,
          "Nested save/overwrite lost target "+reopened.status.name+" / "+again.message+" / dirty "
          +String((int)reopened.status.modified));
    check(fx.readValues()==allParameters,"An open editor changed a recalled parameter");
    check(other.loadPreset(corrupt),"Nested overwrite did not save a valid file");
    const auto previousRecall = other.readValues();
    for (int i=0; i<numKeys; ++i)
    {
        const auto& range = other.state.getParameter(defs[i].id)->getNormalisableRange();
        check(range.snapToLegalValue(previousRecall[i])==range.snapToLegalValue(previousSound[i]),
              "Save before switching changed "+String(defs[i].id));
    }
    reopened.onClick();
    again.resetAll.onClick();
    again.confirm.onClick();
    check(atDefaults(fx) && !reopened.status.modified && !again.isVisible(),"Full reset with active editor bindings");
    fx.editorBeingDeleted(editor.get());
    other.editorBeingDeleted(second.get());
    std::cout << "Preset library: search, favourites, copy, rename, delete, save/discard/cancel, quick switching, "
                 "reset, conflicts, editor reopen and 3 languages x 3 scales passed"
              << (nativeWindow ? " (native window)" : "") << std::endl;
}
