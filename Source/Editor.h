#pragma once
struct Look : LookAndFeel_V4 {
    Look() {
        setColour(TextButton::buttonColourId, panel); setColour(TextButton::textColourOffId, ink);
        setColour(PopupMenu::backgroundColourId, panel); setColour(PopupMenu::highlightedBackgroundColourId, neon.darker(1.2f));
        setColour(ComboBox::outlineColourId, neon.withAlpha(0.3f));
    }
    void drawRotarySlider(Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&) override {
        auto r = Rectangle<int>(x, y, w, h).toFloat().reduced(4);
        const float rad = jmin(r.getWidth(), r.getHeight()) / 2, a = a0 + pos * (a1 - a0);
        const auto c = r.getCentre();
        auto arc = [&](float end, Colour col) { Path p; p.addCentredArc(c.x, c.y, rad, rad, 0, a0, end, true); g.setColour(col); g.strokePath(p, PathStrokeType(4)); };
        arc(a1, neon.withAlpha(0.15f)); arc(a, neon);
        g.setColour(Colour(0xff151a18)); g.fillEllipse(Rectangle<float>(rad * 1.55f, rad * 1.55f).withCentre(c));
        g.setColour(ink); g.drawLine({c.getPointOnCircumference(rad * 0.35f, a), c.getPointOnCircumference(rad * 0.65f, a)}, 2);
    }
};

struct Graph : Component {
    Proc& pr; std::function<void(int)> onSelect; int sel[2] = {1, 3}, drag = -1;
    dsp::FFT fft{11}; dsp::WindowingFunction<float> win{2048, dsp::WindowingFunction<float>::hann};
    float hist[2048]{}, data[4096]{}, spec[1024]{};
    Graph(Proc& p) : pr(p) {}
    float x(double f) const { return 44 + (getWidth() - 52) * (float) (std::log(f / 20) / std::log(1000.0)); }
    double freq(float px) const { return 20 * std::pow(1000.0, jlimit(0.0f, 1.0f, (px - 44) / (getWidth() - 52))); }
    float y(double db) const { return jmap((float) db, 12.0f, -12.0f, 18.0f, getHeight() - 26.0f); }
    double gain(float py) const { return jlimit(-12.0f, 12.0f, jmap(py, 18.0f, getHeight() - 26.0f, 12.0f, -12.0f)); }
    bool hasGain(int i) const { int t = (int) pr.p[i][3]->load(); return t == LowShelf || t == HighShelf || t == Bell; }
    Point<float> point(int i) const { return {x(pr.p[i][0]->load()), y(hasGain(i) ? pr.p[i][1]->load() : 0)}; }
    void update() {
        const auto r = pr.fifo.read(pr.fifo.getNumReady());
        r.forEach([&](int i) { std::memmove(hist, hist + 1, 2047 * sizeof(float)); hist[2047] = pr.ring[i]; });
        std::fill(data, data + 4096, 0.0f); std::copy(hist, hist + 2048, data);
        win.multiplyWithWindowingTable(data, 2048); fft.performFrequencyOnlyForwardTransform(data);
        for (int i = 0; i < 1024; ++i) spec[i] = jmax(data[i] / 512, spec[i] * 0.85f);
        repaint();
    }
    void paint(Graphics& g) override {
        g.setColour(panel); g.fillRoundedRectangle(getLocalBounds().toFloat(), 6);
        g.setFont(13.0f);
        for (int db = -12; db <= 12; db += 6) {
            g.setColour(neon.withAlpha(0.15f)); g.drawHorizontalLine((int) y(db), x(20), x(20000));
            g.setColour(ink); g.drawText((db > 0 ? "+" : "") + String(db), 4, (int) y(db) - 8, 30, 16, Justification::right);
        }
        for (int f : {20,50,100,200,500,1000,2000,5000,10000,20000}) {
            g.setColour(neon.withAlpha(0.15f)); g.drawVerticalLine((int) x(f), y(12), y(-12));
            g.setColour(ink); g.drawText(f < 1000 ? String(f) : String(f / 1000) + "k", (int) x(f) - 18, getHeight() - 20, 36, 16, Justification::centred);
        }
        Path curve, an; an.startNewSubPath(x(20), y(-12));
        Coef c[NB]; for (int i = 0; i < NB; ++i) c[i] = pr.coef(i);
        for (float px = x(20); px <= x(20000); px += 2) {
            const double f = freq(px); double m = 1;
            for (auto& k : c) m *= k.magnitude(f, pr.sr);
            const double mx = pr.mixP->load() / 100.0;   // aproximación de fase para la vista
            const float py = y(jlimit(-12.0, 12.0, Decibels::gainToDecibels(1 - mx + mx * m)));
            px == x(20) ? curve.startNewSubPath(px, py) : curve.lineTo(px, py);
            const float db = Decibels::gainToDecibels(spec[jlimit(0, 1023, (int) (f * 2048 / pr.sr))], -72.0f);
            an.lineTo(px, jmap(db, -72.0f, 0.0f, y(-12), y(12)));
        }
        an.lineTo(x(20000), y(-12)); g.setColour(neon.withAlpha(0.13f)); g.fillPath(an);
        g.setColour(neon.withAlpha(0.25f)); g.strokePath(curve, PathStrokeType(7));
        g.setColour(neon); g.strokePath(curve, PathStrokeType(2.5f));
        for (int i = 0; i < NB; ++i) if (pr.p[i][4]->load() > 0.5f) {
            auto r = Rectangle<float>(16, 16).withCentre(point(i));
            g.setColour(neon); g.fillEllipse(r);
            g.setColour(i == sel[0] || i == sel[1] ? Colours::white : neon.brighter()); g.drawEllipse(r, 2);
        }
    }
    int hit(Point<float> m) const {
        for (int i = 0; i < NB; ++i) if (pr.p[i][4]->load() > 0.5f && point(i).getDistanceFrom(m) < 11) return i;
        return -1;
    }
    void gesture(int i, bool begin) {
        for (auto* k : {"f", "g"}) { auto* q = pr.state.getParameter(id(k, i)); begin ? q->beginChangeGesture() : q->endChangeGesture(); }
    }
    void mouseDown(const MouseEvent& e) override {
        const int i = hit(e.position); drag = -1;
        if (i < 0) return;
        pr.undo.beginNewTransaction();
        sel[pr.p[i][0]->load() < 1000 ? 0 : 1] = i; onSelect(i);
        if (e.mods.isPopupMenu()) {
            PopupMenu m; const char* n[] = {"Low Cut","High Cut","Low Shelf","High Shelf","Band Pass","Bell"};
            for (int t = 0; t < 6; ++t) m.addItem(t + 1, n[t], true, t == (int) pr.p[i][3]->load());
            m.addItem(7, "Desactivar banda");
            Proc* proc = &pr;
            m.showMenuAsync({}, [proc, i](int r) { if (r == 7) proc->set(id("on", i), 0); else if (r > 0) proc->set(id("t", i), (float) r - 1); });
        } else { drag = i; gesture(i, true); }
    }
    void mouseDrag(const MouseEvent& e) override {
        if (drag < 0) return;
        pr.set(id("f", drag), (float) freq(e.position.x));
        if (hasGain(drag)) pr.set(id("g", drag), (float) gain(e.position.y));
    }
    void mouseUp(const MouseEvent&) override { if (drag >= 0) gesture(drag, false); drag = -1; }
    void mouseDoubleClick(const MouseEvent& e) override {
        if (hit(e.position) >= 0) return;
        for (int i = 0; i < NB; ++i) if (pr.p[i][4]->load() < 0.5f) {
            pr.undo.beginNewTransaction();
            pr.set(id("t", i), Bell); pr.set(id("f", i), (float) freq(e.position.x));
            pr.set(id("g", i), (float) gain(e.position.y)); pr.set(id("on", i), 1); break;
        }
    }
};

struct Editor : AudioProcessorEditor, Timer {
    Proc& pr; Look look; Component root; Graph graph;
    Slider knob[7]; std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> att[7];
    TextButton prev{"<"}, name, next{">"}, save{"Guardar"}, del{"Borrar"}, presets{"Presets"}, name2, undo{"Undo"}, ab{"A / B"}, reset{"Reset"};
    std::unique_ptr<AlertWindow> dialog; float inL = 0, outL = 0;

    Editor(Proc& p) : AudioProcessorEditor(p), pr(p), graph(p) {
        setLookAndFeel(&look); addAndMakeVisible(root); root.setBounds(0, 0, 750, 450);
        root.addAndMakeVisible(graph); graph.setBounds(20, 62, 672, 235);
        for (int i = 0; i < 7; ++i) {
            auto& s = knob[i]; root.addAndMakeVisible(s);
            s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag); s.setTextBoxStyle(Slider::TextBoxBelow, false, 80, 18);
            s.setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack); s.setColour(Slider::textBoxTextColourId, ink);
            s.setBounds(i < 6 ? 24 + i * 100 + (i > 2 ? 30 : 0) : 650, 318, 82, 76);
            s.onDragStart = [this] { pr.undo.beginNewTransaction(); };
        }
        attach(6, "mix"); knob[6].textFromValueFunction = [](double v) { return String(roundToInt(v)) + "%"; }; knob[6].updateText();
        graph.onSelect = [this](int) { bind(); }; bind();
        auto add = [this](TextButton& b, int x, int y, int w, std::function<void()> f) { root.addAndMakeVisible(b); b.setBounds(x, y, w, 30); b.onClick = f; };
        add(prev, 230, 16, 32, [this] { step(-1); }); add(name, 266, 16, 230, [this] { menu(name); });
        add(next, 500, 16, 32, [this] { step(1); });
        add(save, 548, 16, 70, [this] { saveDialog(); }); add(del, 622, 16, 60, [this] { remove(); });
        add(presets, 20, 410, 110, [this] { menu(presets); }); add(name2, 146, 410, 200, [this] { menu(name2); });
        add(undo, 512, 410, 60, [this] { pr.undo.undo(); }); add(ab, 580, 410, 66, [this] { swapAB(); });
        add(reset, 654, 410, 74, [this] { pr.loadFactory(factory[0]); });
        setResizable(true, true); setResizeLimits(600, 360, 1500, 900); getConstrainer()->setFixedAspectRatio(750.0 / 450.0);
        setSize(750, 450); startTimerHz(30);
    }
    ~Editor() override { setLookAndFeel(nullptr); }
    void attach(int k, const String& pid) {
        att[k].reset(); att[k] = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(pr.state, pid, knob[k]);
    }
    void bind() {
        for (int side = 0; side < 2; ++side) {
            const int b = graph.sel[side], k = side * 3;
            attach(k, id("f", b)); attach(k + 1, id("g", b)); attach(k + 2, id("q", b));
            knob[k].textFromValueFunction = [](double v) { return v < 1000 ? String(roundToInt(v)) + " Hz" : String(v / 1000, 1) + " kHz"; };
            knob[k + 1].textFromValueFunction = [](double v) { return String(v, 1) + " dB"; };
            knob[k + 2].textFromValueFunction = [](double v) { return String(v, 2); };
            for (int j = 0; j < 3; ++j) knob[k + j].updateText();
        }
    }
    StringArray names() const {
        StringArray a; for (auto& f : factory) a.add(f.name);
        for (auto& f : Proc::folder().findChildFiles(File::findFiles, false, "*.eqfl")) a.add(f.getFileNameWithoutExtension());
        return a;
    }
    void load(const String& n) {
        for (auto& f : factory) if (n == f.name) { pr.loadFactory(f); return; }
        if (auto x = parseXML(Proc::folder().getChildFile(n + ".eqfl"))) { pr.undo.beginNewTransaction(); pr.restore(ValueTree::fromXml(*x)); pr.preset = n; }
    }
    void step(int d) { auto a = names(); load(a[(a.indexOf(pr.preset) + d + a.size()) % a.size()]); }
    void menu(Component& target) {
        PopupMenu m; auto a = names(); for (int i = 0; i < a.size(); ++i) m.addItem(i + 1, a[i], true, a[i] == pr.preset);
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(target),
            [safe = SafePointer<Editor>(this), a](int r) { if (safe != nullptr && r > 0) safe->load(a[r - 1]); });
    }
    void saveDialog() {
        dialog = std::make_unique<AlertWindow>("Guardar preset", "Nombre:", MessageBoxIconType::NoIcon, this);
        dialog->addTextEditor("n", "Mi preset");
        dialog->addButton("Guardar", 1); dialog->addButton("Cancelar", 0);
        dialog->enterModalState(true, ModalCallbackFunction::create([this](int r) {
            auto n = File::createLegalFileName(dialog->getTextEditorContents("n").trim());
            dialog->setVisible(false);
            for (auto& f : factory) if (n.equalsIgnoreCase(f.name)) n << " (mio)";
            if (r != 1 || n.isEmpty()) return;
            Proc::folder().createDirectory(); pr.preset = n;
            if (auto x = pr.snapshot().createXml()) x->writeTo(Proc::folder().getChildFile(n + ".eqfl"));
        }), false);
    }
    void remove() {   // solo presets propios; van a la papelera
        auto f = Proc::folder().getChildFile(pr.preset + ".eqfl");
        if (!f.existsAsFile()) return;
        AlertWindow::showOkCancelBox(MessageBoxIconType::QuestionIcon, "Borrar preset", "Borrar \"" + pr.preset + "\"?", "Borrar", "Cancelar", this,
            ModalCallbackFunction::create([safe = SafePointer<Editor>(this), f](int r) { if (r == 1 && safe != nullptr) { f.moveToTrash(); safe->pr.preset = "Default"; } }));
    }
    void swapAB() {
        pr.slot[pr.ab] = pr.snapshot(); pr.ab ^= 1;
        if (pr.slot[pr.ab].isValid()) pr.restore(pr.slot[pr.ab]);
    }
    void timerCallback() override {
        name.setButtonText(pr.preset); name2.setButtonText(pr.preset); ab.setButtonText(pr.ab ? "B" : "A");
        inL = jmax(pr.inPk.load(), inL * 0.85f); outL = jmax(pr.outPk.load(), outL * 0.85f);
        graph.update(); repaint();
    }
    void paint(Graphics& g) override {
        g.addTransform(AffineTransform::scale(getWidth() / 750.0f));
        g.fillAll(Colour(0xff020802));
        g.setColour(neon); g.drawRoundedRectangle(3, 3, 744, 444, 10, 2);
        const int h[] = {14, 28, 38, 26, 14};
        for (int i = 0; i < 5; ++i) g.fillRoundedRectangle(24.0f + i * 8, 31.0f - h[i] / 2.0f, 5, (float) h[i], 2);
        g.setFont(Font(FontOptions(34.0f, Font::bold | Font::italic)));
        g.drawText("FL", 130, 12, 60, 38, Justification::left); g.setColour(ink); g.drawText("EQ", 72, 12, 56, 38, Justification::left);
        for (int m = 0; m < 2; ++m) {
            const float db = Decibels::gainToDecibels(m ? outL : inL, -60.0f);
            for (int s = 0; s < 24; ++s) {
                g.setColour(db > -60 + s * 2.5f ? (s > 22 ? Colours::red : neon) : neon.withAlpha(0.1f));
                g.fillRect(700 + m * 17, 280 - s * 9, 13, 6);
            }
        }
        g.setColour(ink); g.setFont(13.0f);
        g.drawText("IN  OUT", 695, 289, 45, 14, Justification::centred);
        const char* l[] = {"Freq","Gain","Q","Freq","Gain","Q","Mix"};
        for (int i = 0; i < 7; ++i) g.drawText(l[i], knob[i].getX(), 392, 82, 14, Justification::centred);
    }
    void resized() override { root.setTransform(AffineTransform::scale(getWidth() / 750.0f)); }
};
