// Drive the same JUCE mouse callbacks used by the Standalone and plug-in editors.
void interactionTests(Processor& fx,Component& editor)
{
    defaults(fx.state);
    const auto get = [&](Key k){ return fx.readValues()[k]; };
    const auto set = [&](Key k,float v){ setValue(fx.state,k,v); };
    const auto parameter = [&](Key k){ return fx.state.getParameter(defs[k].id); };
    const auto click = [&](String id)
    {
        auto* b = dynamic_cast<Button*>(find(editor,id));
        check(b && b->isEnabled() && b->isVisible() && b->onClick,"Missing action "+id);
        b->onClick();
    };
    const auto drag = [](Component& c,Point<float> start,Point<float> end)
    {
        c.mouseDown(pointerAt(c,start));
        c.mouseDrag(pointerAt(c,end));
        c.mouseUp(pointerAt(c,end));
    };

    // The same section contributes to both its own dot and the parent page's dot.
    const auto dot = [&](const String& id)
    {
        auto* tab = find(editor,id);
        const auto image = tab->createComponentSnapshot(tab->getLocalBounds());
        const bool top = id.startsWith("tab");
        return image.getPixelAt(tab->getWidth()-(top ? 7 : 16),top ? 8 : tab->getHeight()/2);
    };
    click("tab3");
    click("spaceField");
    const auto empty = dot("tab3");
    set(reverbOn,1);
    check(dot("tab3")==style::white && dot("spaceField")==style::purple,"Missing selected tab dots");
    click("spaceHeadphones");
    check(dot("spaceField")==style::purple && dot("spaceHeadphones")!=style::purple,"Wrong section dot");
    click("tab0");
    check(dot("tab3")==style::pink,"Missing background page dot");
    set(reverbOn,0);
    click("tab3");
    check(dot("tab3")==empty && dot("spaceField")!=style::purple,"Stale tab dots");

    click("tab2");
    auto& curve = *dynamic_cast<ui::GraphicPlot*>(find(editor,"graphicPlot"));
    auto& panel = *find(editor,"tab0")->getParentComponent();
    for (const auto& id : {"zoomGraphic","zoomDynamic"})
    {
        auto* button = dynamic_cast<Button*>(find(editor,id));
        const auto values = fx.readValues();
        button->setToggleState(true,sendNotificationSync);
        const bool graphic = button->getComponentID()=="zoomGraphic";
        check(curve.getParentComponent()->isVisible()==graphic
              && find(editor,"filterPlot")->getParentComponent()->isVisible()!=graphic
              && button->getParentComponent()->getHeight()==495,"EQ zoom");
        layoutTests(panel);
        check(panel.keyPressed(KeyPress(KeyPress::escapeKey)) && curve.getHeight()==143
              && find(editor,"filterPlot")->getHeight()==97 && values==fx.readValues(),"EQ zoom changed settings");
    }
    auto* gainLabel = find(editor,"graphicValue");
    drag(*gainLabel,{18,15},{18,-15});
    check(get(curve.keyAt(curve.selected))>0,"Drag the selected EQ gain");
    click("graphicUndo");
    check(curve.flat(),"EQ gain drag undo");
    for (int bank=0; bank<4; ++bank)
    {
        click("eqBands"+String(bank));
        const int last = curve.grid.size-1;
        const auto from = Point<float>(curve.point(0).x,curve.yFor(-9));
        const auto to = Point<float>(curve.point(last).x,curve.yFor(6));
        const auto middle = curve.keyAt(3);
        GestureCount stroke(*parameter(middle));
        drag(curve,from,to);
        for (int i=0; i<=last; ++i)
        {
            const auto target = -9+15*(curve.point(i).x-from.x)/(to.x-from.x);
            check(std::abs(get(curve.keyAt(i))-target)<0.051f,"Skipped band in fast EQ stroke");
        }
        check(stroke.complete(1),"Unbalanced automation on painted EQ");
        const auto painted = fx.readValues();
        click("graphicFlat");
        check(curve.flat() && stroke.complete(2),"Flatten gesture");
        click("graphicUndo");
        check(painted==fx.readValues() && stroke.complete(3),"Undo painted curve");
        click("graphicUndo");
        check(curve.flat() && stroke.complete(4),"Redo flat curve");
        drag(curve,to,from);
        check(fx.readValues()==painted && stroke.complete(5),"Reverse painting");
        const auto p = curve.point(3);
        drag(curve,p,{to.x,-40});
        auto expected = painted;
        expected[middle]=12;
        check(fx.readValues()==expected && stroke.complete(6),"Node drag changed neighbours");
        curve.mouseDown(pointerAt(curve,curve.point(3)));
        curve.mouseDrag(pointerAt(curve,from));
        click("tab0");
        check(stroke.complete(7),"EQ gesture left open after page change");
        click("tab2");
        set(middle,3);
        check(!curve.undoable,"Stale undo would overwrite automation");
        curve.mouseDown(pointerAt(curve,curve.point(3)));
        curve.mouseDrag(pointerAt(curve,to));
        click("eqBands"+String((bank+1)%4));
        const auto switched = fx.readValues();
        curve.mouseDrag(pointerAt(curve,from));
        curve.mouseUp(pointerAt(curve,from));
        check(switched==fx.readValues() && std::abs(get(middle)-6)<0.01f,"EQ stroke crossed banks");
    }
    defaults(fx.state);
    auto& plot = *dynamic_cast<ui::FilterPlot*>(find(editor,"filterPlot"));
    set(dynamicBands,9);
    for (int i=0; i<10; ++i)
        check(plot.nodeAt(plot.position(i).roundToInt().toFloat())==i,
              "Cannot select default dynamic EQ node "+String(i+1));
    set(dynamicBands,2);
    const auto before = fx.readValues();
    const auto ghost = plot.position(1);
    plot.mouseDown(pointerAt(plot,ghost));
    check(before==fx.readValues() && plot.selected==1,"Ghost click changed a parameter");
    const Point<float> endpoint {plot.xFor(320),plot.yFor(6)};
    plot.mouseDrag(pointerAt(plot,endpoint));
    plot.mouseUp(pointerAt(plot,endpoint));
    check(get(dyn2Freq)==320 && std::abs(get(dyn2Gain)-6)<0.001 && get(filterFreq)==before[filterFreq],
          "First drag on another dynamic band was lost");

    for (auto k : {spectrumFreq,tubeDrive,bassFreq,monoFreq,psyCut,widen})
    {
        click(k==widen ? "tab3" : k==spectrumFreq || k==tubeDrive ? "tab0" : "tab1");
        if (k==widen) click("spaceField");
        auto& pad = *dynamic_cast<ui::XYPad*>(find(editor,String(defs[k].id)+"Pad"));
        const auto y = pad.vertical.key;
        GestureCount gx(*parameter(k)),gy(*parameter(y));
        const auto pos = pad.point();
        drag(pad,pos,{500,-300});
        check(get(k)==defs[k].max && std::abs(get(y)-defs[y].max)<0.001 && gx.complete(1) && gy.complete(1),
              "XY pad drag "+String(defs[k].id));
        pad.mouseDoubleClick(pointerAt(pad,pad.point()));
        check(std::abs(get(k)-defs[k].initial)<0.001 && std::abs(get(y)-defs[y].initial)<0.001,
              "XY reset "+String(defs[k].id));
        if (k==bassFreq || k==monoFreq)
        {
            set(k==bassFreq ? bassMode : monoMode,2);
            drag(pad,pad.point(),{-250,-300});
            check(get(k)==defs[k].initial && gx.complete(2) && get(y)==defs[y].max,"Fixed frequency on XY pad");
        }
    }
    auto& width = *dynamic_cast<ui::CrossoverPlot*>(find(editor,"widthPlot"));
    const auto mid = width.plot().getCentreY();
    const auto split = width.edge(0);
    drag(width,{split,mid},{split+200,mid});
    check(get(imageLow)==400 && get(imageHigh)==4000,"Stereo split did not clamp");
    const float x = 0.5f*(width.edge(0)+width.edge(1));
    drag(width,{x,mid},{x,mid-100});
    check(get(midWidth)==200 && get(lowWidth)==100 && get(highWidth)==100,"Width edit hit wrong band");

    click("tab4");
    click("compressionFet");
    auto& fet = *dynamic_cast<ui::CompressionPlot*>(find(editor,"compressionPlot"));
    check(std::abs(fet.outputAt(-18)+18)<0.001 && std::abs(fet.outputAt(-15)+17)<0.001,
          "FET hard knee or 3:1 slope incorrect");
    set(fetKnee,4);
    check(std::abs(fet.outputAt(0)+12)<0.001 && std::abs(fet.outputAt(-18)+18+1.0/3)<0.001,
          "FET response or knee incorrect");
    drag(fet,{fet.xFor(-18),60},{fet.xFor(-30),60});
    check(get(fetThreshold)==-30,"FET threshold grip");
    drag(fet,fet.handle(),fet.handle()+Point<float>(0,30));
    check(get(fetRatio)>3,"FET ratio grip");
    set(fetKneeAuto,1);
    check(!fet.ratioAvailable(),"Auto knee exposed manual curve");
    click("compressionBands");
    auto& splits = *dynamic_cast<ui::CrossoverPlot*>(find(editor,"splitPlot"));
    for (int n : {3,5})
    {
        set(multiBands,n==3 ? 0 : 1);
        const float m = splits.plot().getCentreY();
        auto start = fx.readValues();
        drag(splits,{splits.plot().getRight(),m},{splits.plot().getRight(),m});
        check(splits.selected==n-1 && start==fx.readValues(),"Click region changed audio");
        drag(splits,{splits.edge(0),m},{900,m});
        check(get(crossoverKey(n,0))==get(crossoverKey(n,1))-1,"Split pushed a neighbour");
    }

    click("tab6");
    auto* link = dynamic_cast<Button*>(find(editor,"linkChannels"));
    auto& input = *dynamic_cast<Label*>(find(editor,"leftGainValue"));
    set(rightGain,-3);
    link->setToggleState(true,sendNotificationSync);
    GestureCount right(*parameter(rightGain));
    input.setText("-5 dB",sendNotificationSync);
    check(std::abs(get(rightGain)+8)<0.001f && right.complete(1),"Channel link did not preserve offset");
    set(leftGain,-12);
    check(std::abs(get(rightGain)+8)<0.001f && right.complete(1),"Link mirrored host automation");
    drag(input,{20,10},{20,-5});
    check(get(leftGain)>-12 && std::abs(get(rightGain)-get(leftGain)-4)<0.001f && right.complete(2),
          "Drag on number was lost");
    link->setToggleState(false,sendNotificationSync);
    const auto linked = get(rightGain);
    input.setText("-3",sendNotificationSync);
    check(get(rightGain)==linked,"Channel link did not release");

    auto& spectrum = *dynamic_cast<ui::Spectrum*>(find(editor,"outputSpectrum"));
    auto event = pointerAt(spectrum,{112,95});
    spectrum.mouseDown(event);
    spectrum.mouseExit(event);
    check(spectrum.selectedColumn()==81,"Frequency pin lost");
    spectrum.mouseDown(event);
    spectrum.mouseExit(event);
    check(spectrum.selectedColumn()==-1,"Frequency pin stuck");

    click("tab5");
    auto& profile = *dynamic_cast<ui::CorrectionCard*>(find(editor,"ddcOnLoad")->getParentComponent());
    TemporaryFile file(".VDC");
    const StringArray paths {file.getFile().getFullPathName()};
    check(file.getFile().replaceWithText("SR_44100:0.25,0,0,0,0\nSR_48000:0.5,0,0,0,0"),"Profile fixture");
    check(profile.isInterestedInFileDrag(paths) && !profile.isInterestedInFileDrag({"wrong.wav"})
          && !profile.isInterestedInFileDrag({"a.vdc","b.vdc"}),"Drop file filtering");
    profile.fileDragEnter(paths,0,0);
    check(profile.hovering,"Missing file drop feedback");
    profile.filesDropped(paths,0,0);
    check(!profile.hovering && !profile.failed && !get(ddcOn) && profile.remove.isEnabled(),"Drop profile");
    const auto revision = fx.correction.revision.load();
    check(file.getFile().replaceWithText("invalid"),"Invalid profile fixture");
    profile.filesDropped(paths,0,0);
    check(profile.failed && revision==fx.correction.revision && profile.data.name==file.getFile().getFileName(),
          "Invalid drop discarded the existing correction");
    click("ddcOnClear");
    click("tab0");
    defaults(fx.state);
    std::cout << "Curve strokes, undo, direct drags, crossovers, channel link, spectrum pin and file drops passed" << std::endl;
}
