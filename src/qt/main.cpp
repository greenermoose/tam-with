#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFontDialog>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QStatusBar>
#include <QStyle>
#include <QTabWidget>
#include <QTextEdit>
#include <QTextStream>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QWidget>
#include <cmath>

#ifndef TAM_WITH_VERSION
#define TAM_WITH_VERSION "0.1.0"
#endif

class ShowcaseCanvas : public QWidget {
public:
    explicit ShowcaseCanvas(QWidget *parent = nullptr) : QWidget(parent) {
        setMinimumSize(520, 290);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

    void setAngle(double deg) {
        angle_deg_ = deg;
        update();
    }

    double angle() const { return angle_deg_; }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::TextAntialiasing, true);

        const int w = width();
        const int h = height();

        // Background gradient
        QLinearGradient bg(0, 0, w, h);
        bg.setColorAt(0.0, QColor(24, 30, 42));
        bg.setColorAt(1.0, QColor(36, 46, 66));
        p.fillRect(rect(), bg);

        // Subtle grid
        p.setPen(QPen(QColor(255, 255, 255, 20), 1));
        for (int x = 24; x < w; x += 24) p.drawLine(x, 0, x, h);
        for (int y = 24; y < h; y += 24) p.drawLine(0, y, w, y);

        // Rounded rectangle with linear gradient fill
        QRectF card(24, 24, 180, 110);
        QLinearGradient cardGrad(card.topLeft(), card.bottomRight());
        cardGrad.setColorAt(0.0, QColor(72, 149, 239));
        cardGrad.setColorAt(1.0, QColor(67, 97, 238));
        p.setBrush(cardGrad);
        p.setPen(QPen(QColor(210, 230, 255), 2));
        p.drawRoundedRect(card, 14, 14);
        p.setPen(Qt::white);
        p.setFont(QFont("Sans", 10, QFont::Bold));
        p.drawText(card.adjusted(12, 12, -12, -12), Qt::AlignLeft | Qt::AlignTop,
                   "QPainter\nRounded Rect\n+ Linear Gradient");

        // Radial gradient sphere
        QPointF center(290, 82);
        QRadialGradient rad(center - QPointF(16, 16), 56);
        rad.setColorAt(0.0, QColor(255, 230, 140));
        rad.setColorAt(0.55, QColor(247, 127, 0));
        rad.setColorAt(1.0, QColor(158, 42, 43));
        p.setBrush(rad);
        p.setPen(Qt::NoPen);
        p.drawEllipse(center, 46, 46);

        // Alpha-blended overlapping circles
        p.setBrush(QColor(239, 71, 111, 155));
        p.drawEllipse(QPointF(74, 205), 36, 36);
        p.setBrush(QColor(6, 214, 160, 155));
        p.drawEllipse(QPointF(112, 205), 36, 36);
        p.setBrush(QColor(255, 209, 102, 155));
        p.drawEllipse(QPointF(93, 175), 36, 36);

        // Cubic Bezier ribbon
        QPainterPath curve;
        curve.moveTo(185, 235);
        curve.cubicTo(240, 145, 315, 270, 380, 175);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(114, 239, 221), 4, Qt::SolidLine, Qt::RoundCap));
        p.drawPath(curve);

        // Animated rotating star on the right
        p.save();
        p.translate(w - 115, h / 2.0);
        p.rotate(angle_deg_);
        QPainterPath star;
        const int points = 6;
        for (int i = 0; i < points * 2; i++) {
            double r = (i % 2 == 0) ? 58.0 : 26.0;
            double a = i * M_PI / points;
            QPointF pt(std::cos(a) * r, std::sin(a) * r);
            if (i == 0) star.moveTo(pt);
            else star.lineTo(pt);
        }
        star.closeSubpath();
        p.setBrush(QColor(181, 23, 158, 190));
        p.setPen(QPen(QColor(247, 37, 133), 2.5));
        p.drawPath(star);
        p.restore();

        // Crisp footer caption inside canvas
        p.setPen(QColor(210, 220, 235));
        p.setFont(QFont("Monospace", 9));
        p.drawText(QRect(16, h - 26, w - 32, 20), Qt::AlignLeft | Qt::AlignVCenter,
                   QString("Qt 6 QPainter vector canvas  |  angle: %1 deg").arg(static_cast<int>(angle_deg_)));
    }

private:
    double angle_deg_ = 25.0;
};

static QString previewFile(const QString &path) {
    QFileInfo info(path);
    QFile f(path);
    QString firstLine = "(unreadable)";
    if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&f);
        firstLine = in.readLine(100);
    }
    return QString("%1 (%2 bytes)\nFirst line: %3").arg(path).arg(info.size()).arg(firstLine);
}

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("tam-with-qt");
    app.setApplicationVersion(TAM_WITH_VERSION);

    QMainWindow win;
    const QString platform = QGuiApplication::platformName();
    win.setWindowTitle(QString("tam-with — Qt %1").arg(qVersion()));
    win.resize(920, 680);

    auto *central = new QWidget(&win);
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(14, 12, 14, 10);
    root->setSpacing(10);

    // Top banner
    auto *banner = new QFrame();
    banner->setFrameShape(QFrame::StyledPanel);
    auto *bannerLay = new QHBoxLayout(banner);
    auto *titleLbl = new QLabel(QString("<b>tam-with — Qt %1 (Widgets)</b>").arg(qVersion()));
    titleLbl->setStyleSheet("font-size: 16px;");
    auto *backendLbl = new QLabel(QString("Backend: <code>%1</code>  |  C++17").arg(platform));
    backendLbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    bannerLay->addWidget(titleLbl);
    bannerLay->addStretch();
    bannerLay->addWidget(backendLbl);
    root->addWidget(banner);

    auto *statusBar = win.statusBar();
    auto setStatus = [statusBar](const QString &msg) {
        statusBar->showMessage(msg);
    };
    setStatus(QString("Ready — Qt %1 on %2").arg(qVersion(), platform));

    auto *tabs = new QTabWidget();
    root->addWidget(tabs, 1);

    // =========================================================================
    // TAB 1: Buttons & Inputs
    // =========================================================================
    auto *tab1 = new QWidget();
    auto *t1Lay = new QVBoxLayout(tab1);
    t1Lay->setSpacing(12);

    auto *btnGroup = new QGroupBox("Buttons");
    auto *btnGrid = new QGridLayout(btnGroup);
    int clicks = 0;
    auto *clickLbl = new QLabel("Button clicks: 0");

    auto *stdBtn = new QPushButton("Standard Button");
    auto *priBtn = new QPushButton("Primary Action");
    priBtn->setStyleSheet("background-color: #2563eb; color: white; font-weight: bold; padding: 6px 12px;");
    auto *desBtn = new QPushButton("Destructive");
    desBtn->setStyleSheet("background-color: #dc2626; color: white; font-weight: bold; padding: 6px 12px;");
    auto *disBtn = new QPushButton("Disabled");
    disBtn->setEnabled(false);
    auto *icoBtn = new QPushButton(win.style()->standardIcon(QStyle::SP_DialogApplyButton), "Icon + Text");
    auto *togBtn = new QPushButton("Toggle Me");
    togBtn->setCheckable(true);

    auto wireClick = [&](QPushButton *b, const QString &name) {
        QObject::connect(b, &QPushButton::clicked, &win, [&, name](bool checked) {
            clicks++;
            clickLbl->setText(QString("Button clicks: %1 (last: %2%3)")
                                  .arg(clicks)
                                  .arg(name)
                                  .arg(b->isCheckable() ? (checked ? " [ON]" : " [OFF]") : ""));
            setStatus(QString("Clicked %1").arg(name));
        });
    };
    wireClick(stdBtn, "Standard");
    wireClick(priBtn, "Primary");
    wireClick(desBtn, "Destructive");
    wireClick(icoBtn, "Icon + Text");
    wireClick(togBtn, "Toggle");

    btnGrid->addWidget(stdBtn, 0, 0);
    btnGrid->addWidget(priBtn, 0, 1);
    btnGrid->addWidget(desBtn, 0, 2);
    btnGrid->addWidget(disBtn, 1, 0);
    btnGrid->addWidget(icoBtn, 1, 1);
    btnGrid->addWidget(togBtn, 1, 2);
    btnGrid->addWidget(clickLbl, 2, 0, 1, 3);
    t1Lay->addWidget(btnGroup);

    auto *selRow = new QHBoxLayout();
    auto *chkBox = new QGroupBox("Checkboxes & Switch");
    auto *chkLay = new QVBoxLayout(chkBox);
    auto *c1 = new QCheckBox("Checked option");
    c1->setChecked(true);
    auto *c2 = new QCheckBox("Unchecked option");
    auto *c3 = new QCheckBox("Disabled option");
    c3->setEnabled(false);
    auto *swBtn = new QPushButton("Switch: OFF");
    swBtn->setCheckable(true);
    QObject::connect(swBtn, &QPushButton::toggled, &win, [swBtn, setStatus](bool on) {
        swBtn->setText(on ? "Switch: ON" : "Switch: OFF");
        setStatus(QString("Switch turned %1").arg(on ? "ON" : "OFF"));
    });
    chkLay->addWidget(c1);
    chkLay->addWidget(c2);
    chkLay->addWidget(c3);
    chkLay->addWidget(swBtn);

    auto *radBox = new QGroupBox("Radio Group");
    auto *radLay = new QVBoxLayout(radBox);
    auto *rGroup = new QButtonGroup(radBox);
    const QStringList radLabels = { "Wayland Native", "Hardware Accelerated", "Minimal Footprint" };
    for (int i = 0; i < radLabels.size(); i++) {
        auto *rb = new QRadioButton(radLabels[i]);
        if (i == 0) rb->setChecked(true);
        rGroup->addButton(rb, i);
        radLay->addWidget(rb);
        QObject::connect(rb, &QRadioButton::toggled, &win, [lbl = radLabels[i], setStatus](bool on) {
            if (on) setStatus(QString("Selected radio: %1").arg(lbl));
        });
    }
    radLay->addStretch();
    selRow->addWidget(chkBox);
    selRow->addWidget(radBox);
    t1Lay->addLayout(selRow);

    auto *inpBox = new QGroupBox("Inputs, Range & Selection");
    auto *inpGrid = new QGridLayout(inpBox);
    auto *textEdit1 = new QLineEdit();
    textEdit1->setPlaceholderText("Type something here...");
    auto *passEdit = new QLineEdit();
    passEdit->setEchoMode(QLineEdit::Password);
    passEdit->setPlaceholderText("Secret password...");
    auto *spin = new QSpinBox();
    spin->setRange(0, 100);
    spin->setValue(42);
    auto *combo = new QComboBox();
    combo->addItems({ "Qt 6 Widgets", "GTK 4", "EFL Elementary", "tam-pane Wayland" });
    auto *slider = new QSlider(Qt::Horizontal);
    slider->setRange(0, 100);
    slider->setValue(65);
    auto *pbar = new QProgressBar();
    pbar->setRange(0, 100);
    pbar->setValue(65);

    QObject::connect(slider, &QSlider::valueChanged, pbar, &QProgressBar::setValue);
    QObject::connect(slider, &QSlider::valueChanged, &win, [setStatus](int v) {
        setStatus(QString("Slider value: %1%").arg(v));
    });
    QObject::connect(combo, &QComboBox::currentTextChanged, &win, [setStatus](const QString &t) {
        setStatus(QString("Dropdown selected: %1").arg(t));
    });

    inpGrid->addWidget(new QLabel("Text entry:"), 0, 0);
    inpGrid->addWidget(textEdit1, 0, 1);
    inpGrid->addWidget(new QLabel("Password:"), 0, 2);
    inpGrid->addWidget(passEdit, 0, 3);
    inpGrid->addWidget(new QLabel("Spinbox:"), 1, 0);
    inpGrid->addWidget(spin, 1, 1);
    inpGrid->addWidget(new QLabel("Dropdown:"), 1, 2);
    inpGrid->addWidget(combo, 1, 3);
    inpGrid->addWidget(new QLabel("Slider:"), 2, 0);
    inpGrid->addWidget(slider, 2, 1, 1, 3);
    inpGrid->addWidget(new QLabel("Linked bar:"), 3, 0);
    inpGrid->addWidget(pbar, 3, 1, 1, 3);
    t1Lay->addWidget(inpBox);
    t1Lay->addStretch();
    tabs->addTab(tab1, "1. Buttons & Inputs");

    // =========================================================================
    // TAB 2: Text & Typography
    // =========================================================================
    auto *tab2 = new QWidget();
    auto *t2Lay = new QVBoxLayout(tab2);

    auto *typoBox = new QGroupBox("Typography Scale & Rich Text");
    auto *typoLay = new QVBoxLayout(typoBox);
    auto *dispLbl = new QLabel("Display Heading — Crisp Subpixel Typography");
    dispLbl->setStyleSheet("font-size: 22px; font-weight: bold;");
    auto *headLbl = new QLabel("Section Heading — Balanced Hierarchy");
    headLbl->setStyleSheet("font-size: 16px; font-weight: 600;");
    auto *bodyLbl = new QLabel(
        "Body copy: Compare kerning, line height, and hinting across Qt 6, GTK 4, and EFL. "
        "Rich markup supports <b>bold</b>, <i>italic</i>, <u>underline</u>, "
        "<span style='color:#2563eb;'>colored accents</span>, and <code>inline_code()</code>.");
    bodyLbl->setWordWrap(true);
    auto *capLbl = new QLabel("Caption text — secondary metadata, timestamps, and subtle hints.");
    capLbl->setStyleSheet("font-size: 11px; color: gray;");
    typoLay->addWidget(dispLbl);
    typoLay->addWidget(headLbl);
    typoLay->addWidget(bodyLbl);
    typoLay->addWidget(capLbl);
    t2Lay->addWidget(typoBox);

    auto *editRow = new QHBoxLayout();
    auto *edGroup = new QGroupBox("Editable Multi-line Text");
    auto *edLay = new QVBoxLayout(edGroup);
    auto *multiEdit = new QTextEdit();
    multiEdit->setPlainText("Edit this text to test cursor movement, selection, clipboard, and wrapping.\n"
                            "Line 2: The quick brown fox jumps over the lazy dog 0123456789.");
    auto *countLbl = new QLabel();
    auto updateCounts = [multiEdit, countLbl]() {
        const QString s = multiEdit->toPlainText();
        const int words = s.trimmed().isEmpty() ? 0 : s.trimmed().split(QRegularExpression("\\s+")).size();
        countLbl->setText(QString("Characters: %1  |  Words: %2").arg(s.size()).arg(words));
    };
    updateCounts();
    QObject::connect(multiEdit, &QTextEdit::textChanged, &win, updateCounts);
    edLay->addWidget(multiEdit);
    edLay->addWidget(countLbl);

    auto *codeGroup = new QGroupBox("Read-Only Monospace Code Sample");
    auto *codeLay = new QVBoxLayout(codeGroup);
    auto *codeView = new QPlainTextEdit();
    codeView->setReadOnly(true);
    QFont mono("Monospace", 10);
    mono.setStyleHint(QFont::Monospace);
    codeView->setFont(mono);
    codeView->setPlainText(
        "// Qt 6 Widgets signal/slot example\n"
        "auto *btn = new QPushButton(\"Launch\");\n"
        "QObject::connect(btn, &QPushButton::clicked, [] {\n"
        "    qInfo() << \"Hello from Qt 6 on Wayland!\";\n"
        "});\n");
    codeLay->addWidget(codeView);

    editRow->addWidget(edGroup, 1);
    editRow->addWidget(codeGroup, 1);
    t2Lay->addLayout(editRow, 1);
    tabs->addTab(tab2, "2. Text & Typography");

    // =========================================================================
    // TAB 3: Lists & Data
    // =========================================================================
    auto *tab3 = new QWidget();
    auto *t3Lay = new QVBoxLayout(tab3);

    auto *listsRow = new QHBoxLayout();
    auto *listGroup = new QGroupBox("Selectable List");
    auto *listLay = new QVBoxLayout(listGroup);
    auto *listWidget = new QListWidget();
    struct ListItemDef { QStyle::StandardPixmap icon; const char *label; };
    const ListItemDef items[] = {
        { QStyle::SP_ComputerIcon, "tam-pane — Wayland Compositor" },
        { QStyle::SP_CommandLink,  "tam-last — Terminal Emulator" },
        { QStyle::SP_FileIcon,     "tam-view — Markdown & Mermaid Viewer" },
        { QStyle::SP_DirIcon,      "tam-file — File Manager" },
        { QStyle::SP_DriveHDIcon,  "tam-with — Toolkit Showcase" },
    };
    for (const auto &it : items) {
        listWidget->addItem(new QListWidgetItem(win.style()->standardIcon(it.icon), it.label));
    }
    auto *listSelLbl = new QLabel("Selected: (none)");
    QObject::connect(listWidget, &QListWidget::currentTextChanged, &win, [listSelLbl, setStatus](const QString &t) {
        listSelLbl->setText("Selected: " + t);
        setStatus("List item: " + t);
    });
    listLay->addWidget(listWidget);
    listLay->addWidget(listSelLbl);

    auto *treeGroup = new QGroupBox("Multi-Column Tree / Table");
    auto *treeLay = new QVBoxLayout(treeGroup);
    auto *tree = new QTreeWidget();
    tree->setHeaderLabels({ "Toolkit", "Language", "Wayland" });
    tree->setSortingEnabled(true);
    auto *qtNode = new QTreeWidgetItem(tree, { "Qt 6", "C++17", "Native (libqwayland)" });
    new QTreeWidgetItem(qtNode, { "Qt6Widgets", "C++", "QPainter / QStyle" });
    new QTreeWidgetItem(qtNode, { "QFileDialog", "C++", "XDG Portal / Native" });
    auto *gtkNode = new QTreeWidgetItem(tree, { "GTK 4", "C17", "Native (GDK Wayland)" });
    new QTreeWidgetItem(gtkNode, { "Cairo + GSK", "C", "GPU / Software" });
    new QTreeWidgetItem(gtkNode, { "GtkFileDialog", "C", "XDG Portal" });
    auto *eflNode = new QTreeWidgetItem(tree, { "EFL", "C17", "ecore_wl2 (wayland_shm)" });
    new QTreeWidgetItem(eflNode, { "Elementary", "C", "Edje Themes" });
    new QTreeWidgetItem(eflNode, { "Elm_Fileselector", "C", "In-Toolkit Picker" });
    tree->expandAll();
    tree->resizeColumnToContents(0);
    treeLay->addWidget(tree);

    listsRow->addWidget(listGroup, 1);
    listsRow->addWidget(treeGroup, 2);
    t3Lay->addLayout(listsRow, 1);

    auto *progGroup = new QGroupBox("Activity & Progress");
    auto *progLay = new QHBoxLayout(progGroup);
    auto *pulseBar = new QProgressBar();
    pulseBar->setRange(0, 100);
    pulseBar->setValue(50);
    auto *pulseBtn = new QPushButton("Toggle Indeterminate Busy");
    pulseBtn->setCheckable(true);
    QObject::connect(pulseBtn, &QPushButton::toggled, &win, [pulseBar, setStatus](bool busy) {
        if (busy) {
            pulseBar->setRange(0, 0);
            setStatus("Indeterminate progress active");
        } else {
            pulseBar->setRange(0, 100);
            pulseBar->setValue(50);
            setStatus("Determinate progress (50%)");
        }
    });
    progLay->addWidget(pulseBar, 1);
    progLay->addWidget(pulseBtn);
    t3Lay->addWidget(progGroup);
    tabs->addTab(tab3, "3. Lists & Data");

    // =========================================================================
    // TAB 4: Graphics & Drawing
    // =========================================================================
    auto *tab4 = new QWidget();
    auto *t4Lay = new QVBoxLayout(tab4);
    auto *canvas = new ShowcaseCanvas();
    t4Lay->addWidget(canvas, 1);

    auto *gfxCtrl = new QHBoxLayout();
    auto *animChk = new QCheckBox("Animate");
    animChk->setChecked(true);
    auto *angleSlider = new QSlider(Qt::Horizontal);
    angleSlider->setRange(0, 360);
    angleSlider->setValue(25);
    auto *resetGfxBtn = new QPushButton("Reset Angle");
    gfxCtrl->addWidget(animChk);
    gfxCtrl->addWidget(new QLabel("Angle:"));
    gfxCtrl->addWidget(angleSlider, 1);
    gfxCtrl->addWidget(resetGfxBtn);
    t4Lay->addLayout(gfxCtrl);

    auto *animTimer = new QTimer(&win);
    animTimer->setInterval(33);
    QObject::connect(animTimer, &QTimer::timeout, &win, [canvas, angleSlider]() {
        int next = (static_cast<int>(canvas->angle()) + 2) % 360;
        angleSlider->blockSignals(true);
        angleSlider->setValue(next);
        angleSlider->blockSignals(false);
        canvas->setAngle(next);
    });
    animTimer->start();

    QObject::connect(animChk, &QCheckBox::toggled, &win, [animTimer](bool on) {
        if (on) animTimer->start();
        else animTimer->stop();
    });
    QObject::connect(angleSlider, &QSlider::valueChanged, &win, [canvas](int v) {
        canvas->setAngle(v);
    });
    QObject::connect(resetGfxBtn, &QPushButton::clicked, &win, [canvas, angleSlider]() {
        angleSlider->setValue(25);
        canvas->setAngle(25);
    });

    auto *iconBar = new QGroupBox("Standard Theme Icons");
    auto *iconLay = new QHBoxLayout(iconBar);
    const QStyle::StandardPixmap stdIcons[] = {
        QStyle::SP_DirOpenIcon, QStyle::SP_DialogSaveButton, QStyle::SP_FileIcon,
        QStyle::SP_MessageBoxInformation, QStyle::SP_MessageBoxWarning, QStyle::SP_TrashIcon
    };
    for (auto sp : stdIcons) {
        auto *ic = new QLabel();
        ic->setPixmap(win.style()->standardIcon(sp).pixmap(28, 28));
        ic->setAlignment(Qt::AlignCenter);
        iconLay->addWidget(ic);
    }
    t4Lay->addWidget(iconBar);
    tabs->addTab(tab4, "4. Graphics");

    // =========================================================================
    // TAB 5: Dialogs & File Pickers
    // =========================================================================
    auto *tab5 = new QWidget();
    auto *t5Lay = new QVBoxLayout(tab5);

    auto *dlgGrid = new QGridLayout();
    auto *openBtn = new QPushButton("Open File Picker...");
    auto *saveBtn = new QPushButton("Save File Picker...");
    auto *dirBtn = new QPushButton("Select Folder...");
    auto *alertBtn = new QPushButton("Alert / Confirm Dialog...");
    auto *colorBtn = new QPushButton("Color Picker...");
    auto *fontBtn = new QPushButton("Font Picker...");

    auto *resultBox = new QGroupBox("Dialog Result");
    auto *resLay = new QVBoxLayout(resultBox);
    auto *resultLbl = new QLabel("Click any button above to test Qt 6 native/portal dialogs.");
    resultLbl->setWordWrap(true);
    auto *swatch = new QFrame();
    swatch->setFixedSize(160, 36);
    swatch->setFrameShape(QFrame::Box);
    swatch->setStyleSheet("background-color: #3b82f6;");
    auto *fontSample = new QLabel("Font preview: The quick brown fox jumps over the lazy dog.");
    resLay->addWidget(resultLbl);
    resLay->addWidget(swatch);
    resLay->addWidget(fontSample);

    QObject::connect(openBtn, &QPushButton::clicked, &win, [&win, resultLbl, setStatus]() {
        QString path = QFileDialog::getOpenFileName(&win, "Open File (Qt 6)");
        if (!path.isEmpty()) {
            resultLbl->setText("Opened: " + previewFile(path));
            setStatus("Opened file: " + path);
        } else {
            setStatus("Open file canceled");
        }
    });
    QObject::connect(saveBtn, &QPushButton::clicked, &win, [&win, resultLbl, setStatus]() {
        QString path = QFileDialog::getSaveFileName(&win, "Save File (Qt 6)", "example.txt");
        if (!path.isEmpty()) {
            resultLbl->setText("Save destination: " + path);
            setStatus("Save path: " + path);
        } else {
            setStatus("Save file canceled");
        }
    });
    QObject::connect(dirBtn, &QPushButton::clicked, &win, [&win, resultLbl, setStatus]() {
        QString path = QFileDialog::getExistingDirectory(&win, "Select Folder (Qt 6)");
        if (!path.isEmpty()) {
            resultLbl->setText("Selected folder: " + path);
            setStatus("Folder: " + path);
        } else {
            setStatus("Folder selection canceled");
        }
    });
    QObject::connect(alertBtn, &QPushButton::clicked, &win, [&win, resultLbl, setStatus]() {
        auto ans = QMessageBox::question(&win, "Qt 6 Confirmation",
                                         "Do you like how Qt 6 Widgets look on tam-pane?");
        QString txt = (ans == QMessageBox::Yes) ? "Yes" : "No";
        resultLbl->setText("Confirmation dialog response: " + txt);
        setStatus("Alert response: " + txt);
    });
    QObject::connect(colorBtn, &QPushButton::clicked, &win, [&win, swatch, resultLbl, setStatus]() {
        QColor c = QColorDialog::getColor(QColor("#3b82f6"), &win, "Pick Color (Qt 6)");
        if (c.isValid()) {
            swatch->setStyleSheet(QString("background-color: %1;").arg(c.name()));
            resultLbl->setText("Picked color: " + c.name());
            setStatus("Picked color: " + c.name());
        }
    });
    QObject::connect(fontBtn, &QPushButton::clicked, &win, [&win, fontSample, resultLbl, setStatus]() {
        bool ok = false;
        QFont f = QFontDialog::getFont(&ok, fontSample->font(), &win, "Pick Font (Qt 6)");
        if (ok) {
            fontSample->setFont(f);
            resultLbl->setText(QString("Picked font: %1, %2 pt").arg(f.family()).arg(f.pointSize()));
            setStatus("Picked font: " + f.family());
        }
    });

    dlgGrid->addWidget(openBtn, 0, 0);
    dlgGrid->addWidget(saveBtn, 0, 1);
    dlgGrid->addWidget(dirBtn, 0, 2);
    dlgGrid->addWidget(alertBtn, 1, 0);
    dlgGrid->addWidget(colorBtn, 1, 1);
    dlgGrid->addWidget(fontBtn, 1, 2);
    t5Lay->addLayout(dlgGrid);
    t5Lay->addWidget(resultBox);
    t5Lay->addStretch();
    tabs->addTab(tab5, "5. Dialogs & Pickers");

    win.setCentralWidget(central);
    win.show();
    return app.exec();
}
