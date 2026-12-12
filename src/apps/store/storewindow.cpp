#include "storewindow.h"

#include <QDialog>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

#include "categories.h"
#include "core/arabiccount.h"
#include "core/fieldchrome.h"
#include "core/theme.h"
#include "ui/alignment.h"
#include "tokens.h"

namespace sakhr::store {
namespace {

// The two nouns this window counts. برنامج takes every one of the five shapes;
// حزمة is the same noun for 11 and up, because the accusative of a taa marbuta
// is not written, so its last two forms are one word.
const arabic::Counted programForms{
    QStringLiteral("برنامج واحد"), QStringLiteral("برنامجان"), QStringLiteral("برامج"),
    QStringLiteral("برنامجًا"), QStringLiteral("برنامج")};
const arabic::Counted packageForms{
    QStringLiteral("حزمة واحدة"), QStringLiteral("حزمتان"), QStringLiteral("حزم"),
    QStringLiteral("حزمة"), QStringLiteral("حزمة")};


QLabel *text(const QString &content, int pixelSize, const QColor &colour,
             QFont::Weight weight = QFont::Normal)
{
    auto *label = new QLabel(content);
    label->setFont(theme::arabicFont(pixelSize, weight));
    QPalette palette = label->palette();
    palette.setColor(QPalette::WindowText, colour);
    label->setPalette(palette);
    label->setAlignment(sakhr::ui::rightTop());
    label->setWordWrap(false);
    return label;
}

// A run of Latin text inside an Arabic line. Without the embedding marks the
// bidi algorithm breaks "0.39.0-r1 · Video player" at the separator and the
// release jumps to the wrong end, which reads as a typo rather than a version.
QString ltr(const QString &text)
{
    return QString(QChar(0x202A)) + text + QChar(0x202C);
}

// A scrolling column of rows, the shape both sections use.
QScrollArea *rowScroller(QVBoxLayout **rows, const QString &fill)
{
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *holder = new QWidget;
    holder->setStyleSheet(QStringLiteral("background: %1;").arg(fill));
    *rows = new QVBoxLayout(holder);
    (*rows)->setContentsMargins(16, 4, 16, 8);
    (*rows)->setSpacing(0);
    (*rows)->addStretch(1);
    scroll->setWidget(holder);
    // A slim scrollbar in the pane's own greys, on the side the layout puts it.
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll->setStyleSheet(QStringLiteral(
        "QScrollBar:vertical { background: transparent; width: 8px; margin: 0; }"
        "QScrollBar::handle:vertical { background: #c2c6cb; border-radius: 4px; min-height: 24px; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }"
        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }"));
    return scroll;
}

// The tab strip and the small buttons are the shell's fields: a light fill, one
// border, a 5px corner. Selected is the pane's own grey, so the open section
// reads as joined to what is under it.
// Both states have the same box, so selecting a tab never shifts the other one
// under the pointer: same padding, same border widths, and the selection shows
// as a fill and an underline rather than as a change in size.
QString tabStyle(bool on)
{
    return on ? QStringLiteral("QPushButton { background: #f1f2f4; border: 1px solid #c2c6cb;"
                               " border-bottom: 2px solid #2c2f33; border-radius: 5px;"
                               " color: #2c2f33; padding: 4px 14px; }")
              : QStringLiteral("QPushButton { background: transparent; border: 1px solid transparent;"
                               " border-bottom: 2px solid transparent; color: #6f757d;"
                               " padding: 4px 14px; }"
                               "QPushButton:hover { background: #e9ebee; border-radius: 5px; }");
}

QString buttonStyle()
{
    // The field's chrome comes from core: the same button in another window is
    // the same button, not a second set of hex values that drifts.
    return sakhr::pane::buttonChrome();
}

QFrame *divider()
{
    auto *line = new QFrame();
    line->setFixedHeight(1);
    line->setFrameShape(QFrame::NoFrame);
    line->setStyleSheet(QStringLiteral("background: #d5d8dc;"));
    return line;
}

// What the confirmation says before anything changes: the package and its
// version, the size when apk tells us, and the rest of the transaction when the
// resolve drags something in. No numbers, no confirmation.
QString summaryFor(const packages::Package &package, const QString &sizeText,
                   const QStringList &extra, bool planReported, bool arabicIndic)
{
    QString text = QStringLiteral("%1 %2").arg(package.name, package.fullVersion());
    // A missing number is said in words. An empty line where a size should be
    // is the confirmation quietly not telling the person what they are agreeing
    // to, which is the one thing it exists to do.
    text += QStringLiteral("\nالحجم: %1")
                .arg(sizeText.isEmpty() ? QStringLiteral("apk ما قالش") : sizeText);
    if (!planReported) {
        text += QStringLiteral("\napk ما قالش هنجيب إيه كمان معاها.");
    } else if (!extra.isEmpty()) {
        text += QStringLiteral("\nهيجيب معاه كمان %1:")
                    .arg(arabic::counted(extra.size(), packageForms, arabicIndic));
        for (const QString &name : extra)
            text += QStringLiteral("\n• ") + name;
    }
    return text;
}

} // namespace

QLabel *makeRowLabel(const QString &content)
{
    return text(content, tokens::fontRowLabel, tokens::rowLabel, QFont::DemiBold);
}

// apk answers in its own words, and those words are not a sentence a person
// should have to read. The common ones get a plain line; anything else keeps
// apk's text, because an unknown failure is better shown than guessed at.
QString plainApkError(const QString &error)
{
    // apk not being on the machine is not apk refusing a request, and dressing
    // it up as a refusal makes a missing package manager look like a bad package.
    if (error.contains(QStringLiteral("مفيش apk")))
        return QStringLiteral("مفيش apk على الجهاز ده، فمفيش حاجة تتثبت.");
    const QString lower = error.toLower();
    if (lower.contains(QLatin1String("no such package"))
        || lower.contains(QLatin1String("unable to select")))
        return QStringLiteral("مفيش حزمة بالاسم ده. جرّب جزء من الاسم.");
    if (lower.contains(QLatin1String("temporary error"))
        || lower.contains(QLatin1String("temporary failure"))
        || lower.contains(QLatin1String("try again later"))
        || lower.contains(QLatin1String("unable to connect"))
        || lower.contains(QLatin1String("connection refused"))
        || lower.contains(QLatin1String("could not connect"))
        || lower.contains(QLatin1String("check repositories file"))
        || lower.contains(QLatin1String("could not resolve"))
        || lower.contains(QLatin1String("host not found"))
        || lower.contains(QLatin1String("no such host"))
        || lower.contains(QLatin1String("network"))
        || lower.contains(QLatin1String("dns")))
        return QStringLiteral("مفيش نت، أو المستودع مش رادّ. اتأكد من الشبكة وجرّب تاني.");
    return QStringLiteral("apk رفض الطلب: ") + error.simplified();
}

StoreWindow::StoreWindow(QWidget *parent)
    : FrameWindow(QStringLiteral("المتجر — صخر"), parent)
{
    setLayoutDirection(Qt::RightToLeft);
    resize(tokens::windowWidth, tokens::windowHeight);
    setMinimumSize(560, 380);

    buildChrome();

    // The installed list is read once when the window opens. The index is not
    // refreshed here: on a slow machine that is a freeze on the first click, so
    // it happens when the person asks for it.
    readInstalledState();
    if (installedKnown_ || !packages::available())
        setStatus(QStringLiteral("اختار قسم من برامج النظام، أو دوّر على حزمة."));

    // No permanent line here about a missing apk. The catalogue is still worth
    // reading, and the sentence belongs at the moment the person tries to
    // install, not across the bottom of a window that otherwise works.
}

void StoreWindow::buildChrome()
{
    // The pane's own fill, so the strips above and below the list are the
    // window's grey rather than the desktop showing through.
    contentArea()->setAutoFillBackground(true);
    QPalette panePalette = contentArea()->palette();
    panePalette.setColor(QPalette::Window, tokens::paneBg);
    contentArea()->setPalette(panePalette);

    auto *outer = new QVBoxLayout(contentArea());
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    // ---- the two doors, inside the window ---------------------------------
    // Before this, the choice was a toolkit dialog that appeared first: not our
    // frame, not our buttons, and the wrong side for Arabic. The choice is a
    // strip of two tabs now, and the window opens on the first.
    auto *tabs = new QWidget;
    tabs->setStyleSheet(QStringLiteral("background: #e2e4e7;"
                                       "border-bottom: 1px solid #c2c6cb;"));
    auto *tabLine = new QHBoxLayout(tabs);
    tabLine->setContentsMargins(tokens::panePaddingH, 6, tokens::panePaddingH, 6);
    tabLine->setSpacing(6);
    // The order is fixed here, not inherited: a tab bar keeps its order and only
    // moves the selection, and a strip whose order followed the selection would
    // put the other tab under the pointer.
    tabs->setLayoutDirection(Qt::RightToLeft);

    systemTab_ = new QPushButton(QStringLiteral("برامج النظام"));
    searchTab_ = new QPushButton(QStringLiteral("بحث في الحزم"));
    for (QPushButton *tab : {systemTab_, searchTab_}) {
        tab->setFont(theme::arabicFont(tokens::fontRowLabel, QFont::DemiBold));
        tab->setCursor(Qt::PointingHandCursor);
        tab->setCheckable(true);
        tab->setStyleSheet(tabStyle(false));
        tabLine->addWidget(tab, 0);
    }
    // One width for both, taken once: whatever the style adds for the selected
    // state, neither tab can change size, so neither can move when the
    // selection does.
    const int tabWidth = qMax(systemTab_->sizeHint().width(), searchTab_->sizeHint().width());
    systemTab_->setFixedWidth(tabWidth);
    searchTab_->setFixedWidth(tabWidth);
    tabLine->addStretch(1);
    connect(systemTab_, &QPushButton::clicked, this, [this]() { showSection(Section::System); });
    connect(searchTab_, &QPushButton::clicked, this, [this]() { showSection(Section::Search); });
    outer->addWidget(tabs);

    stack_ = new QStackedWidget;

    // ---- section one: the programs the distro ships -----------------------
    auto *systemPage = new QWidget;
    auto *systemOuter = new QVBoxLayout(systemPage);
    systemOuter->setContentsMargins(0, 0, 0, 0);
    systemOuter->setSpacing(0);

    auto *systemHead = new QHBoxLayout();
    systemHead->setContentsMargins(tokens::panePaddingH, 10, tokens::panePaddingH, 2);
    systemHead->setSpacing(8);
    systemTitle_ = text(QStringLiteral("برامج النظام"), tokens::fontRowLabel, tokens::paneTitle,
                        QFont::DemiBold);
    systemHead->addWidget(systemTitle_, 1);
    back_ = new QPushButton(QStringLiteral("رجوع"));
    back_->setFont(theme::arabicFont(tokens::fontNote));
    back_->setCursor(Qt::PointingHandCursor);
    back_->setStyleSheet(buttonStyle());
    back_->hide();
    connect(back_, &QPushButton::clicked, this, [this]() { showCategories(); });
    systemHead->addWidget(back_, 0);
    systemOuter->addLayout(systemHead);

    systemOuter->addWidget(rowScroller(&systemRows_, QStringLiteral("#f1f2f4")), 1);
    stack_->addWidget(systemPage);

    // ---- section two: search ----------------------------------------------
    auto *searchPage = new QWidget;
    auto *searchOuter = new QVBoxLayout(searchPage);
    searchOuter->setContentsMargins(0, 0, 0, 0);
    searchOuter->setSpacing(0);

    auto *top = new QWidget;
    auto *topLine = new QHBoxLayout(top);
    topLine->setContentsMargins(tokens::panePaddingH, 10, tokens::panePaddingH, 6);
    topLine->setSpacing(8);

    search_ = new QLineEdit;
    search_->setLayoutDirection(Qt::RightToLeft);
    search_->setAlignment(Qt::AlignRight | Qt::AlignAbsolute);
    search_->setFont(theme::arabicFont(tokens::fontRowLabel));
    search_->setPlaceholderText(QStringLiteral("اسم الحزمة"));
    search_->setStyleSheet(sakhr::pane::inputChrome());
    topLine->addWidget(search_, 1);

    refresh_ = new QPushButton(QStringLiteral("حدّث القايمة"));
    refresh_->setFont(theme::arabicFont(tokens::fontRowLabel));
    refresh_->setCursor(Qt::PointingHandCursor);
    refresh_->setStyleSheet(buttonStyle());
    topLine->addWidget(refresh_, 0);
    searchOuter->addWidget(top);

    updated_ = text(QStringLiteral("القايمة من apk، ولسه محدّثتهاش."), tokens::fontNote,
                    tokens::rowDesc);
    updated_->setContentsMargins(tokens::panePaddingH, 0, tokens::panePaddingH, 6);
    searchOuter->addWidget(updated_);

    searchOuter->addWidget(rowScroller(&searchRows_, QStringLiteral("#f1f2f4")), 1);
    stack_->addWidget(searchPage);

    outer->addWidget(stack_, 1);

    // ---- the line every click answers on -----------------------------------
    status_ = text(QString(), tokens::fontNote, tokens::noteText);
    status_->setWordWrap(true);
    status_->setAlignment(Qt::AlignRight | Qt::AlignVCenter | Qt::AlignAbsolute);
    status_->setContentsMargins(tokens::panePaddingH, 6, tokens::panePaddingH, 8);

    // A way out of a failed read that does not mean closing the window. It is
    // only on screen while the read is failing, so the ordinary footer is still
    // one line of words.
    // The sentence and its way out are one thing and sit together: a retry at the
    // far end of an empty window from the sentence it answers reads as a stray.
    failure_ = text(QString(), tokens::fontNote, tokens::noteText);
    failure_->setWordWrap(true);
    failure_->setAlignment(Qt::AlignRight | Qt::AlignVCenter | Qt::AlignAbsolute);
    failure_->hide();

    retry_ = new QPushButton(QStringLiteral("جرّب تاني"));
    retry_->setFont(theme::arabicFont(tokens::fontNote));
    retry_->setCursor(Qt::PointingHandCursor);
    retry_->setStyleSheet(sakhr::pane::buttonChrome());
    retry_->hide();
    connect(retry_, &QPushButton::clicked, this, [this]() { retryInstalledState(); });

    auto *foot = new QHBoxLayout();
    foot->setContentsMargins(0, 0, 0, 0);
    foot->setSpacing(8);
    // Right to left: the count keeps its corner, then the failure and its button
    // together, so neither state displaces the other.
    foot->addWidget(status_, 0, Qt::AlignVCenter);
    foot->addStretch(1);
    foot->addWidget(failure_, 0, Qt::AlignVCenter);
    foot->addWidget(retry_, 0, Qt::AlignVCenter);
    outer->addLayout(foot);

    connect(search_, &QLineEdit::returnPressed, this, [this]() {
        currentCategory_ = -1;
        search(search_->text());
    });
    connect(refresh_, &QPushButton::clicked, this, [this]() { refreshIndex(); });

    // The first section opens on the categories themselves, which is the
    // window's front page.
    showSection(Section::System);
    showCategories();
}

void StoreWindow::showSection(Section section)
{
    section_ = section;
    stack_->setCurrentIndex(section == Section::System ? 0 : 1);
    systemTab_->setChecked(section == Section::System);
    searchTab_->setChecked(section == Section::Search);
    systemTab_->setStyleSheet(tabStyle(section == Section::System));
    searchTab_->setStyleSheet(tabStyle(section == Section::Search));
    if (section == Section::Search) {
        search_->setFocus();
        if (results_.isEmpty() && emptyWords_.isEmpty())
            setStatus(QStringLiteral("اكتب اسم حزمة، أو اختار قسم من برامج النظام."));
    } else if (currentCategory_ < 0) {
        setStatus(QStringLiteral("اختار قسم، أو دوّر على حزمة."));
    }
}

bool StoreWindow::systemTabOnTheRight() const
{
    if (!systemTab_ || !searchTab_)
        return false;
    auto *self = const_cast<StoreWindow *>(this);
    // Positions are only meaningful once the layouts have run, which a check
    // that never shows the window has to ask for explicitly.
    if (self->layout())
        self->layout()->activate();
    if (systemTab_->parentWidget() && systemTab_->parentWidget()->layout())
        systemTab_->parentWidget()->layout()->activate();
    return systemTab_->mapTo(self, QPoint(0, 0)).x()
           > searchTab_->mapTo(self, QPoint(0, 0)).x();
}

QString StoreWindow::tabGeometryForCheck() const
{
    if (!systemTab_ || !searchTab_)
        return QString();
    auto *self = const_cast<StoreWindow *>(this);
    if (self->layout())
        self->layout()->activate();
    if (systemTab_->parentWidget() && systemTab_->parentWidget()->layout())
        systemTab_->parentWidget()->layout()->activate();
    const QPoint s = systemTab_->mapTo(self, QPoint(0, 0));
    const QPoint q = searchTab_->mapTo(self, QPoint(0, 0));
    return QStringLiteral("system %1x%2@%3, search %4x%5@%6")
        .arg(systemTab_->width()).arg(systemTab_->height()).arg(s.x())
        .arg(searchTab_->width()).arg(searchTab_->height()).arg(q.x());
}

bool StoreWindow::tabWidthsMatch() const
{
    return systemTab_ && searchTab_ && systemTab_->width() == searchTab_->width();
}

QString StoreWindow::sectionTitle() const
{
    return systemTitle_ ? systemTitle_->text() : QString();
}

int StoreWindow::categoryRowCount() const
{
    return categories().size();
}

QString StoreWindow::categoryRowText(int index) const
{
    const QVector<Category> &list = categories();
    if (index < 0 || index >= list.size())
        return QString();
    return QStringLiteral("%1 · %2")
        .arg(list.at(index).label,
             arabic::counted(list.at(index).packages.size(), programForms, settings_.arabicDigits()));
}

// The first section's own page: the categories as rows, which is what the store
// opens on. The list lives in categories.cpp, so a rename is one line there.
void StoreWindow::showCategories()
{
    currentCategory_ = -1;
    if (systemTitle_)
        systemTitle_->setText(QStringLiteral("برامج النظام"));
    if (back_)
        back_->hide();
    clearInto(systemRows_);
    results_.clear();
    emptyWords_.clear();

    const QVector<Category> &list = categories();
    for (int i = 0; i < list.size(); ++i) {
        auto *row = new QWidget;
        auto *line = new QHBoxLayout(row);
        line->setContentsMargins(0, 7, 0, 7);
        line->setSpacing(10);

        // One line per category: the name, then how many programs are in it.
        // Six of them fit without a scroll, which is the whole point of the
        // first section being the front page.
        line->addWidget(text(list.at(i).label, tokens::fontRowLabel, tokens::rowLabel,
                             QFont::DemiBold),
                        0, Qt::AlignVCenter);
        line->addWidget(text(arabic::counted(list.at(i).packages.size(), programForms,
                                            settings_.arabicDigits()),
                             tokens::fontRowDesc, tokens::rowDesc),
                        0, Qt::AlignVCenter);
        line->addStretch(1);

        auto *open = new QPushButton(QStringLiteral("افتح"));
        open->setFont(theme::arabicFont(tokens::fontRowDesc));
        open->setCursor(Qt::PointingHandCursor);
        open->setStyleSheet(buttonStyle());
        line->addWidget(open, 0, Qt::AlignVCenter);
        connect(open, &QPushButton::clicked, this, [this, i]() { selectCategory(i); });

        systemRows_->insertWidget(systemRows_->count() - 1, row);
        if (i + 1 < list.size())
            systemRows_->insertWidget(systemRows_->count() - 1, divider());
    }
    if (section_ == Section::System)
        setStatus(QStringLiteral("اختار قسم، أو دوّر على حزمة."));
}

// The package rows of the open category, in the first section.
void StoreWindow::renderSystem()
{
    renderRows(systemRows_, results_, emptyWords_);
}

void StoreWindow::clearInto(QVBoxLayout *into)
{
    if (!into)
        return;
    while (into->count() > 1) {
        QLayoutItem *item = into->takeAt(0);
        if (item->widget()) {
            // Hidden first: deleteLater only runs when the event loop delivers
            // deferred deletes, and until then a widget taken out of the layout
            // keeps its old geometry and stays on screen, on top of the new rows.
            item->widget()->hide();
            item->widget()->deleteLater();
        }
        delete item;
    }
}

int StoreWindow::categoryCount() const
{
    return categories().size();
}

QString StoreWindow::categoryLabel(int index) const
{
    const QVector<Category> &list = categories();
    return index >= 0 && index < list.size() ? list.at(index).label : QString();
}

void StoreWindow::selectCategory(int index)
{
    const QVector<Category> &list = categories();
    if (index < 0 || index >= list.size())
        return;
    currentCategory_ = index;
    showSection(Section::System);
    if (systemTitle_)
        systemTitle_->setText(list.at(index).label);
    if (back_)
        back_->show();

    // A category is a handful of names looked up one by one; the first that
    // apk knows is enough to show, and anything it does not know is left out
    // rather than shown as a broken row.
    QVector<packages::Package> found;
    QString error;
    for (const QString &name : list.at(index).packages) {
        const QVector<packages::Package> one = packages::search(name, &error);
        for (const packages::Package &package : one) {
            if (package.name == name) {
                found.append(package);
                break;
            }
        }
    }
    if (!error.isEmpty() && found.isEmpty()) {
        showResults({}, plainApkError(error));
        return;
    }
    showResults(found, QStringLiteral("مفيش حاجة في القسم ده على المستودع."));
}

void StoreWindow::search(const QString &term)
{
    showSection(Section::Search);
    if (search_ && search_->text() != term)
        search_->setText(term);
    if (term.trimmed().isEmpty()) {
        showResults({}, QStringLiteral("اكتب اسم حزمة عشان تدوّر."));
        return;
    }
    QString error;
    const QVector<packages::Package> found = packages::search(term.trimmed(), &error);
    if (!error.isEmpty()) {
        showResults({}, plainApkError(error));
        return;
    }
    showResults(found, QStringLiteral("مفيش حزمة بالاسم ده. جرّب جزء من الاسم."));
}

void StoreWindow::refreshIndex()
{
    ++refreshes_;
    // `apk update` is the one command that talks to the repository; a search
    // reads the index it leaves behind. The button runs it and shows its own
    // output, then the line says when it last ran.
    updated_->setText(QStringLiteral("بحدّث القايمة…"));
    setStatus(QStringLiteral("بحدّث القايمة…"));
    QString error;
    const bool ok = packages::update(&error, [this](const QString &line) {
        if (!line.trimmed().isEmpty())
            setStatus(line);
    });
    if (!ok) {
        updated_->setText(QStringLiteral("التحديث ما جابش نتيجة."));
        setStatus(plainApkError(error));
        return;
    }
    updated_->setText(QStringLiteral("القايمة اتحدّثت دلوقتي."));
    setStatus(QStringLiteral("القايمة اتحدّثت."));
}

void StoreWindow::showResults(const QVector<packages::Package> &list, const QString &emptyWords)
{
    results_ = list;
    emptyWords_ = list.isEmpty() ? emptyWords : QString();
    renderRows(section_ == Section::System ? systemRows_ : searchRows_, results_, emptyWords_);
    // The count is the list counting itself, and a failed read of the machine has
    // nothing to do with it, so it stays in its corner whatever else is said.
    setStatus(arabic::counted(list.size(), packageForms, settings_.arabicDigits())
              + QStringLiteral("."));
}

// Draws package rows into one of the two sections. Called again after a change
// so the row that changed says so, instead of the page going on saying تسطيب
// about a package that is now on the machine.
void StoreWindow::renderRows(QVBoxLayout *into, const QVector<packages::Package> &list,
                             const QString &emptyWords)
{
    clearInto(into);
    if (list.isEmpty()) {
        // An empty page looks broken; a sentence does not.
        auto *label = text(emptyWords, tokens::fontRowDesc, tokens::rowDesc);
        label->setWordWrap(true);
        label->setContentsMargins(0, 14, 0, 14);
        into->insertWidget(0, label);
        return;
    }

    for (int i = 0; i < list.size(); ++i) {
        auto *row = new QWidget;
        auto *line = new QHBoxLayout(row);
        line->setContentsMargins(0, tokens::rowPaddingV, 0, tokens::rowPaddingV);
        line->setSpacing(10);

        auto *words = new QVBoxLayout();
        words->setContentsMargins(0, 0, 0, 0);
        words->setSpacing(2);
        words->addWidget(text(list.at(i).name, tokens::fontRowLabel, tokens::rowLabel,
                              QFont::DemiBold));
        // Three states, and the third one is not a shade of the second: a row
        // whose installed state could not be read says «مش معروف» and offers no
        // button, because a تسطيب that installs something already installed is a
        // worse answer than "I do not know".
        const bool known = installedKnown_;
        const bool installed = known && installedNames_.contains(list.at(i).name);
        // The state is the word a person is looking for, so it goes first, at
        // the right where an Arabic line starts. apk's own metadata follows as
        // one Latin run, so the bidi algorithm cannot push the Arabic to the end.
        QString english = list.at(i).fullVersion();
        if (!list.at(i).description.isEmpty())
            english += QStringLiteral(" · ") + list.at(i).description;
        const QString detail = installed
                                   ? QStringLiteral("متسطّبة · ") + ltr(english)
                                   : ltr(english);
        words->addWidget(text(detail, tokens::fontRowDesc, tokens::rowDesc));
        line->addLayout(words, 1);

        auto *action = new QPushButton(rowActionText(i));
        action->setFont(theme::arabicFont(tokens::fontRowDesc));
        action->setEnabled(rowActionEnabled(i));
        action->setCursor(known ? Qt::PointingHandCursor : Qt::ArrowCursor);
        if (!known) {
            // A disabled control dims its own text, and on the screens this distro
            // is built for that grey reads as an empty button rather than as a
            // state. The chrome and the arrow cursor carry "you cannot press
            // this"; the words stay legible at a glance, so the disabled text
            // colour is the row's own ink rather than the platform's grey.
            action->setStyleSheet(
                QStringLiteral("QPushButton:disabled { background: %1; border: 1px solid %2;"
                               " border-radius: %3px; padding: 4px 14px; }")
                    .arg(sakhr::pane::noteBg.name(), sakhr::pane::fieldBorder.name())
                    .arg(sakhr::pane::radiusField));
            QPalette palette = action->palette();
            palette.setColor(QPalette::Disabled, QPalette::ButtonText, sakhr::pane::rowLabel);
            palette.setColor(QPalette::Disabled, QPalette::WindowText, sakhr::pane::rowLabel);
            action->setPalette(palette);
        }
        action->setStyleSheet(sakhr::pane::buttonChrome());
        line->addWidget(action, 0, Qt::AlignVCenter);
        connect(action, &QPushButton::clicked, this, [this, i, installed]() {
            if (installed)
                removeRow(i);
            else
                installRow(i);
        });

        into->insertWidget(into->count() - 1, row);
        if (i + 1 < list.size())
            into->insertWidget(into->count() - 1, divider());
    }
}

void StoreWindow::setStatus(const QString &message)
{
    if (status_)
        status_->setText(message);
}

// The installed state is a fact about the machine, read from apk. When that read
// fails the window must not fall back on "nothing is installed": an empty list
// with an error is not knowing, and drawing it as a fact is how a person ends up
// pressing تسطيب on a package they already have.
void StoreWindow::readInstalledState()
{
    installedNames_.clear();
    if (!packages::available()) {
        // No package manager at all: that is said where it bites, when a category
        // is opened or تسطيب is pressed, not as a line under every screen.
        installedKnown_ = false;
        if (retry_)
            retry_->hide();
        return;
    }

    QString error;
    const QVector<packages::Package> installed = packages::installed(&error);
    for (const packages::Package &package : installed)
        installedNames_.append(package.name);
    installedKnown_ = error.isEmpty();
    if (retry_)
        retry_->setVisible(!installedKnown_);
    if (failure_) {
        failure_->setText(installedKnown_ ? QString()
                                          : QStringLiteral("معرفتش أقرا حالة الحزم من apk."));
        failure_->setVisible(!installedKnown_);
    }
}

void StoreWindow::retryInstalledState()
{
    readInstalledState();
    repaintRows();
    // A retry that fails says the same sentence again; it never quietly turns into
    // a claim that everything is uninstalled. A retry that works says so.
    if (installedKnown_)
        setStatus(QStringLiteral("قرأت حالة الحزم من apk."));
}

void StoreWindow::repaintRows()
{
    if (section_ == Section::System && currentCategory_ >= 0) {
        selectCategory(currentCategory_);
        return;
    }
    renderRows(section_ == Section::System ? systemRows_ : searchRows_, results_, emptyWords_);
}

QString StoreWindow::rowActionText(int index) const
{
    if (index < 0 || index >= results_.size())
        return QString();
    if (!installedKnown_)
        return QStringLiteral("مش معروف");
    return installedNames_.contains(results_.at(index).name) ? QStringLiteral("شيل")
                                                             : QStringLiteral("تسطيب");
}

bool StoreWindow::rowActionEnabled(int index) const
{
    return index >= 0 && index < results_.size() && installedKnown_;
}

QString StoreWindow::retryButtonText() const
{
    return retry_ ? retry_->text() : QString();
}

bool StoreWindow::retryButtonVisible() const
{
    // isHidden(), not isVisible(): the checks ask a window that was never shown,
    // and a widget in a hidden window is "not visible" without being hidden.
    return retry_ && !retry_->isHidden();
}

bool StoreWindow::event(QEvent *event)
{
    // Coming back to the window is when somebody else's install shows up: a
    // terminal, the installer, anything that is not this window.
    if (event->type() == QEvent::WindowActivate) {
        const QStringList before = installedNames_;
        const bool knewBefore = installedKnown_;
        readInstalledState();
        if (installedNames_ != before || installedKnown_ != knewBefore)
            repaintRows();
    }
    return FrameWindow::event(event);
}

QString StoreWindow::statusText() const
{
    // What the person reads: the failure when there is one, otherwise the count.
    if (failure_ && !failure_->isHidden() && !failure_->text().isEmpty())
        return failure_->text();
    return status_ ? status_->text() : QString();
}

QString StoreWindow::countText() const
{
    return status_ ? status_->text() : QString();
}

QString StoreWindow::emptyText() const
{
    return emptyWords_;
}

int StoreWindow::resultCount() const
{
    return results_.size();
}

QString StoreWindow::rowText(int index) const
{
    if (index < 0 || index >= results_.size())
        return QString();
    const packages::Package &package = results_.at(index);
    const bool installed = installedNames_.contains(package.name);
    return package.name + QStringLiteral(" ")
           + (installed ? QStringLiteral("متسطّبة ") : QString())
           + package.fullVersion()
           + (package.description.isEmpty() ? QString() : QStringLiteral(" · ") + package.description);
}

QString StoreWindow::confirmSummary(int index) const
{
    if (index < 0 || index >= results_.size())
        return QString();
    const packages::Package &package = results_.at(index);
    const qint64 size = packages::installedSize(package.name);
    const packages::Plan plan = packages::plan(package.name);
    QStringList extra;
    for (const QString &name : plan.packages) {
        if (!name.startsWith(package.name))
            extra.append(name);
    }
    return summaryFor(package, packages::humanSize(size), extra, plan.reported,
                      settings_.arabicDigits());
}

bool StoreWindow::installRow(int index, bool ask)
{
    if (index < 0 || index >= results_.size())
        return false;
    const packages::Package package = results_.at(index);

    // Said where it bites: the list stays browsable, and this is what the person
    // gets when they press تسطيب on a machine with no package manager.
    if (!packages::available()) {
        setStatus(QStringLiteral("مفيش apk على الجهاز ده، فمفيش حاجة تتثبت."));
        return false;
    }

    // The confirmation, in the same frame as the rest of the shell, with the
    // numbers the person needs to say yes to a real thing.
    if (!ask) {
        // The checks drive the same path without a dialog; everything after
        // this point is identical to what a click does.
    } else {
    QDialog confirm(this);
    confirm.setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    confirm.setAttribute(Qt::WA_TranslucentBackground);
    confirm.setLayoutDirection(Qt::RightToLeft);
    confirm.setModal(true);
    auto *layout = new QVBoxLayout(&confirm);
    layout->setContentsMargins(16, 14, 16, 14);
    auto *title = new QLabel(QStringLiteral("تسطيب ") + package.name);
    title->setFont(theme::arabicFont(14, QFont::DemiBold));
    layout->addWidget(title);
    auto *body = new QLabel(confirmSummary(index));
    body->setFont(theme::arabicFont(tokens::fontRowDesc));
    body->setWordWrap(true);
    layout->addWidget(body);
    auto *buttons = new QHBoxLayout();
    auto *go = new QPushButton(QStringLiteral("تسطيب"));
    auto *cancel = new QPushButton(QStringLiteral("إلغاء"));
    go->setDefault(true);
    buttons->addWidget(go);
    buttons->addWidget(cancel);
    layout->addLayout(buttons);
    connect(go, &QPushButton::clicked, &confirm, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, &confirm, &QDialog::reject);
    if (confirm.exec() != QDialog::Accepted) {
        setStatus(QStringLiteral("اتلغى، ومفيش حاجة اتغيرت."));
        return false;
    }
    }

    setStatus(QStringLiteral("بسطّب ") + package.name + QStringLiteral("…"));
    QString error;
    const bool ok = packages::install(package.name, &error, [this](const QString &line) {
        if (!line.trimmed().isEmpty())
            setStatus(line);
    });
    if (!ok) {
        setStatus(error.simplified());
        return false;
    }
    // The exit code is not proof: the installed list is asked again.
    if (!packages::isInstalled(package.name)) {
        setStatus(QStringLiteral("apk خلّص من غير خطأ، بس الحزمة مش في القايمة. مش هقول إنها اتسطّبت."));
        return false;
    }
    if (!installedNames_.contains(package.name))
        installedNames_.append(package.name);
    showResults(results_, emptyWords_);
    setStatus(QStringLiteral("اتسطّبت ") + package.name + QStringLiteral("."));
    return true;
}

bool StoreWindow::removeRow(int index, bool ask)
{
    if (index < 0 || index >= results_.size())
        return false;
    const packages::Package package = results_.at(index);
    if (ask) {
        QDialog confirm(this);
        confirm.setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
        confirm.setAttribute(Qt::WA_TranslucentBackground);
        confirm.setLayoutDirection(Qt::RightToLeft);
        confirm.setModal(true);
        auto *layout = new QVBoxLayout(&confirm);
        layout->setContentsMargins(16, 14, 16, 14);
        auto *title = new QLabel(QStringLiteral("تشيل ") + package.name + QStringLiteral("؟"));
        title->setFont(theme::arabicFont(14, QFont::DemiBold));
        layout->addWidget(title);
        auto *body = new QLabel(QStringLiteral("هتتشال %1 بس. أي حاجة بتعتمد عليها هتفضل متسطّبة.")
                                    .arg(package.name));
        body->setFont(theme::arabicFont(tokens::fontRowDesc));
        body->setWordWrap(true);
        layout->addWidget(body);
        auto *buttons = new QHBoxLayout();
        auto *go = new QPushButton(QStringLiteral("شيل"));
        auto *cancel = new QPushButton(QStringLiteral("إلغاء"));
        buttons->addWidget(go);
        buttons->addWidget(cancel);
        layout->addLayout(buttons);
        connect(go, &QPushButton::clicked, &confirm, &QDialog::accept);
        connect(cancel, &QPushButton::clicked, &confirm, &QDialog::reject);
        if (confirm.exec() != QDialog::Accepted) {
            setStatus(QStringLiteral("اتلغى، ومفيش حاجة اتغيرت."));
            return false;
        }
    }
    setStatus(QStringLiteral("بشيل ") + package.name + QStringLiteral("…"));
    QString error;
    const bool ok = packages::remove(package.name, &error, [this](const QString &line) {
        if (!line.trimmed().isEmpty())
            setStatus(line);
    });
    if (!ok) {
        setStatus(error.simplified());
        return false;
    }
    if (packages::isInstalled(package.name)) {
        setStatus(QStringLiteral("apk قال إنها اتشالت، بس هي لسه في القايمة."));
        return false;
    }
    installedNames_.removeAll(package.name);
    showResults(results_, emptyWords_);
    // What depended on it stays: apk del does not remove orphans, and a store
    // that quietly removed them could break a working machine.
    setStatus(QStringLiteral("اتشالت ") + package.name
              + QStringLiteral(". أي حاجة كانت بتعتمد عليها فضلت متسطّبة."));
    return true;
}

} // namespace sakhr::store
