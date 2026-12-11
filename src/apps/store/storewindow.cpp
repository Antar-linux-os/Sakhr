#include "storewindow.h"

#include <QDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>
#include <QVBoxLayout>

#include "categories.h"
#include "core/theme.h"
#include "tokens.h"

namespace sakhr::store {
namespace {

QLabel *text(const QString &content, int pixelSize, const QColor &colour,
             QFont::Weight weight = QFont::Normal)
{
    auto *label = new QLabel(content);
    label->setFont(theme::arabicFont(pixelSize, weight));
    QPalette palette = label->palette();
    palette.setColor(QPalette::WindowText, colour);
    label->setPalette(palette);
    label->setAlignment(Qt::AlignRight | Qt::AlignTop);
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
                   const QStringList &extra, bool planReported)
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
        text += QStringLiteral("\nهيجيب معاه كمان %1 حزمة:").arg(extra.size());
        for (const QString &name : extra)
            text += QStringLiteral("\n• ") + name;
    }
    return text;
}

} // namespace

// apk answers in its own words, and those words are not a sentence a person
// should have to read. The common ones get a plain line; anything else keeps
// apk's text, because an unknown failure is better shown than guessed at.
QString plainApkError(const QString &error)
{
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
    QString error;
    const QVector<packages::Package> installed = packages::installed(&error);
    for (const packages::Package &package : installed)
        installedNames_.append(package.name);
    if (!error.isEmpty())
        setStatus(plainApkError(error));
    else
        setStatus(QStringLiteral("قول اسم الحزمة، أو اختار قسم."));

    if (!packages::available())
        setStatus(QStringLiteral("مفيش apk على الجهاز ده، فمفيش حاجة تتثبت."));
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

    // ---- search, above everything -----------------------------------------
    auto *top = new QWidget;
    auto *topLine = new QHBoxLayout(top);
    topLine->setContentsMargins(tokens::panePaddingH, 8, tokens::panePaddingH, 8);
    topLine->setSpacing(8);

    search_ = new QLineEdit;
    search_->setLayoutDirection(Qt::RightToLeft);
    search_->setAlignment(Qt::AlignRight | Qt::AlignAbsolute);
    search_->setFont(theme::arabicFont(tokens::fontRowLabel));
    search_->setPlaceholderText(QStringLiteral("دوّر على حزمة"));
    topLine->addWidget(search_, 1);

    refresh_ = new QPushButton(QStringLiteral("حدّث"));
    refresh_->setFont(theme::arabicFont(tokens::fontRowLabel));
    refresh_->setStyleSheet(QStringLiteral(
        "QPushButton { background: #f7f8f9; border: 1px solid #c2c6cb; border-radius: 5px;"
        " color: #33363a; padding: 4px 12px; }"
        "QPushButton:hover { background: #ffffff; }"));
    topLine->addWidget(refresh_, 0);
    outer->addWidget(top);

    updated_ = text(QStringLiteral("القايمة من apk، ولسه محدّثتهاش."), tokens::fontNote,
                    tokens::rowDesc);
    updated_->setContentsMargins(tokens::panePaddingH, 0, tokens::panePaddingH, 6);
    outer->addWidget(updated_);

    // ---- sidebar and rows --------------------------------------------------
    auto *body = new QHBoxLayout();
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(0);

    auto *results = new QScrollArea;
    results->setWidgetResizable(true);
    results->setFrameShape(QFrame::NoFrame);
    auto *holder = new QWidget;
    holder->setStyleSheet(QStringLiteral("background: #f1f2f4;"));
    rows_ = new QVBoxLayout(holder);
    rows_->setContentsMargins(tokens::panePaddingH, 4, tokens::panePaddingH, 8);
    rows_->setSpacing(0);
    rows_->addStretch(1);
    results->setWidget(holder);

    // The categories: one list, in categories.cpp, so a rename is one line.
    sidebar_ = new QWidget;
    sidebar_->setFixedWidth(tokens::sidebarWidth);
    sidebar_->setStyleSheet(QStringLiteral("background: #e2e4e7;"
                                           "border-left: 1px solid #c2c6cb;"));
    auto *side = new QVBoxLayout(sidebar_);
    side->setContentsMargins(6, 8, 6, 8);
    side->setSpacing(2);
    const QVector<Category> &list = categories();
    for (int i = 0; i < list.size(); ++i) {
        auto *row = new QPushButton(list.at(i).label);
        row->setFlat(true);
        row->setCursor(Qt::PointingHandCursor);
        row->setFont(theme::arabicFont(tokens::fontRowLabel));
        row->setStyleSheet(QStringLiteral(
            "QPushButton { text-align: right; padding: 3px 8px; border: none;"
            " color: #3d4146; background: transparent; }"
            "QPushButton:hover { background: #e6e8ea; border-radius: 5px; }"));
        connect(row, &QPushButton::clicked, this, [this, i]() { selectCategory(i); });
        side->addWidget(row);
    }
    side->addStretch(1);

    // Right to left: the sidebar goes in first, so it lands on the right and the
    // rows take the rest, exactly as the Settings window has them.
    body->addWidget(sidebar_, 0);
    body->addWidget(results, 1);

    outer->addLayout(body, 1);

    // ---- the line every click answers on -----------------------------------
    status_ = text(QString(), tokens::fontNote, tokens::noteText);
    status_->setWordWrap(true);
    status_->setAlignment(Qt::AlignRight | Qt::AlignVCenter | Qt::AlignAbsolute);
    status_->setContentsMargins(tokens::panePaddingH, 6, tokens::panePaddingH, 8);
    outer->addWidget(status_);

    connect(search_, &QLineEdit::returnPressed, this, [this]() {
        currentCategory_ = -1;
        search(search_->text());
    });
    connect(refresh_, &QPushButton::clicked, this, [this]() { refreshIndex(); });
}

void StoreWindow::clearRows()
{
    while (rows_->count() > 1) {
        QLayoutItem *item = rows_->takeAt(0);
        if (item->widget())
            item->widget()->deleteLater();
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
    renderRows();
    if (list.isEmpty())
        setStatus(QStringLiteral("0 حزمة."));
    else
        setStatus(QStringLiteral("%1 حزمة.").arg(list.size()));
}

// Draws the rows from results_ and installedNames_. Called again after a change
// so the row that changed says so, instead of the page going on saying تسطيب
// about a package that is now on the machine.
void StoreWindow::renderRows()
{
    clearRows();
    const QVector<packages::Package> list = results_;
    if (list.isEmpty()) {
        // An empty page looks broken; a sentence does not.
        auto *label = text(emptyWords_, tokens::fontRowDesc, tokens::rowDesc);
        label->setWordWrap(true);
        label->setContentsMargins(0, 14, 0, 14);
        rows_->insertWidget(0, label);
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
        const bool installed = installedNames_.contains(list.at(i).name);
        QStringList parts;
        if (installed)
            parts.append(QStringLiteral("متسطّبة"));
        parts.append(ltr(list.at(i).fullVersion()));
        if (!list.at(i).description.isEmpty())
            parts.append(ltr(list.at(i).description));
        const QString detail = parts.join(QStringLiteral(" · "));
        words->addWidget(text(detail, tokens::fontRowDesc, tokens::rowDesc));
        line->addLayout(words, 1);

        auto *action = new QPushButton(installed ? QStringLiteral("شيل") : QStringLiteral("تسطيب"));
        action->setFont(theme::arabicFont(tokens::fontRowDesc));
        action->setCursor(Qt::PointingHandCursor);
        action->setStyleSheet(QStringLiteral(
            "QPushButton { background: #f7f8f9; border: 1px solid #c2c6cb; border-radius: 5px;"
            " color: #33363a; padding: 3px 14px; }"
            "QPushButton:hover { background: #ffffff; }"
            "QPushButton:pressed { background: #e6e8ea; }"));
        line->addWidget(action, 0, Qt::AlignVCenter);
        connect(action, &QPushButton::clicked, this, [this, i, installed]() {
            if (installed)
                removeRow(i);
            else
                installRow(i);
        });

        rows_->insertWidget(rows_->count() - 1, row);
        if (i + 1 < list.size())
            rows_->insertWidget(rows_->count() - 1, divider());
    }
}

void StoreWindow::setStatus(const QString &message)
{
    if (status_)
        status_->setText(message);
}

QString StoreWindow::statusText() const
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
    return summaryFor(package, packages::humanSize(size), extra, plan.reported);
}

bool StoreWindow::installRow(int index, bool ask)
{
    if (index < 0 || index >= results_.size())
        return false;
    const packages::Package package = results_.at(index);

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
    renderRows();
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
    renderRows();
    // What depended on it stays: apk del does not remove orphans, and a store
    // that quietly removed them could break a working machine.
    setStatus(QStringLiteral("اتشالت ") + package.name
              + QStringLiteral(". أي حاجة كانت بتعتمد عليها فضلت متسطّبة."));
    return true;
}

} // namespace sakhr::store
