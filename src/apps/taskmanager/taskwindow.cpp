#include "taskwindow.h"

#include <functional>

#include <QCoreApplication>
#include <QDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QLineEdit>
#include <QMouseEvent>
#include <QScrollArea>
#include <QTimer>
#include <QVBoxLayout>

#include "core/arabiccount.h"
#include "core/fieldchrome.h"
#include "core/theme.h"
#include "ui/alignment.h"
#include "tokens.h"

namespace sakhr::taskmanager {
namespace {

QLabel *text(const QString &content, int pixelSize, const QColor &colour,
             QFont::Weight weight = QFont::Normal)
{
    auto *label = new QLabel(content);
    label->setFont(theme::arabicFont(pixelSize, weight));
    QPalette palette = label->palette();
    palette.setColor(QPalette::WindowText, colour);
    label->setPalette(palette);
    return label;
}

// A command line is a Latin run inside an Arabic line, and the bidi algorithm
// moves it to the wrong end without this.
QString ltr(const QString &words)
{
    return QStringLiteral("\u202A") + words + QStringLiteral("\u202C");
}

// A column heading that can be clicked. A button cannot be told where its text
// goes (QPushButton ignores text-align in a stylesheet here), so the heading is a
// label that answers a click: the same alignment as the values under it, and a
// pointer that says it is pressable.
class ClickLabel : public QLabel
{
public:
    using Callback = std::function<void()>;
    ClickLabel(const QString &words, Callback on_click)
        : QLabel(words), on_click_(std::move(on_click))
    {
        setCursor(Qt::PointingHandCursor);
    }

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (on_click_)
            on_click_();
        QLabel::mousePressEvent(event);
    }

private:
    Callback on_click_;
};

QLabel *headButton(const QString &words, std::function<void()> on_click)
{
    auto *heading = new ClickLabel(words, std::move(on_click));
    heading->setFont(theme::arabicFont(tokens::fontNote, QFont::DemiBold));
    heading->setAlignment(sakhr::ui::rightMiddle());
    QPalette palette = heading->palette();
    palette.setColor(QPalette::WindowText, tokens::rowDesc);
    heading->setPalette(palette);
    return heading;
}

QFrame *divider()
{
    auto *line = new QFrame();
    line->setFixedHeight(1);
    line->setStyleSheet(QStringLiteral("background: %1;").arg(tokens::rowDivider.name()));
    return line;
}

QWidget *rowScroller(QVBoxLayout **into)
{
    auto *area = new QScrollArea();
    area->setWidgetResizable(true);
    area->setFrameShape(QFrame::NoFrame);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    area->setStyleSheet(QStringLiteral("QScrollArea { background: %1; border: none; }"
                                       "QScrollBar:vertical { background: %1; width: 8px; margin: 0; }"
                                       "QScrollBar::handle:vertical { background: %2; border-radius: 4px;"
                                       " min-height: 24px; }"
                                       "QScrollBar::add-line, QScrollBar::sub-line { height: 0; }"
                                       "QScrollBar::add-page, QScrollBar::sub-page { background: none; }")
                            .arg(tokens::paneBg.name(), tokens::rowDivider.name()));
    auto *body = new QWidget();
    body->setLayoutDirection(Qt::RightToLeft);
    body->setStyleSheet(QStringLiteral("background: %1;").arg(tokens::paneBg.name()));
    auto *layout = new QVBoxLayout(body);
    layout->setContentsMargins(tokens::panePaddingH, 0, tokens::panePaddingH, 8);
    layout->setSpacing(0);
    layout->addStretch(1);
    area->setWidget(body);
    *into = layout;
    return area;
}

// A tenth of something, written the way a person writes it: the point goes
// between the digits, and a value under one keeps its leading zero. A tenths
// value of 0 used to come out as «.٠», a number with nothing in front of the
// point.
QString tenthsText(int tenths, bool arabicDigits)
{
    QString number = arabic::digits(tenths, arabicDigits);
    while (number.size() < 2)
        number.prepend(arabic::digits(0, arabicDigits));
    number.insert(number.size() - 1, QStringLiteral("."));
    return number;
}

} // namespace

TaskWindow::TaskWindow(QWidget *parent)
    : FrameWindow(QStringLiteral("مدير المهام — صخر"), parent)
{
    setLayoutDirection(Qt::RightToLeft);
    resize(tokens::windowWidth, tokens::windowHeight);
    setMinimumSize(560, 380);
    buildChrome();
    refresh();

    // A task manager that does not move is a screenshot. One second is the rate a
    // person can read without the rows jumping under the cursor.
    auto *timer = new QTimer(this);
    timer->setInterval(1000);
    connect(timer, &QTimer::timeout, this, [this]() { refresh(); });
    timer->start();
}

void TaskWindow::buildChrome()
{
    contentArea()->setStyleSheet(QStringLiteral("background: %1;").arg(tokens::paneBg.name()));
    auto *outer = new QVBoxLayout(contentArea());
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    // ---- the title and the machine's own totals ---------------------------
    auto *head = new QWidget();
    head->setLayoutDirection(Qt::RightToLeft);
    head->setStyleSheet(QStringLiteral("background: %1;").arg(tokens::paneBg.name()));
    auto *headLine = new QVBoxLayout(head);
    headLine->setContentsMargins(tokens::panePaddingH, tokens::panePaddingV,
                                 tokens::panePaddingH, 6);
    headLine->setSpacing(2);
    headLine->addWidget(text(QStringLiteral("مدير المهام"), tokens::fontRowLabel + 2,
                             tokens::paneTitle, QFont::DemiBold));
    auto *source = text(QStringLiteral("من /proc مباشرة · النسبة بين قراءتين"),
                        tokens::fontNote, tokens::rowDesc);
    headLine->addWidget(source);
    outer->addWidget(head);

    // ---- the columns, named once, above the rows --------------------------
    auto *columns = new QWidget();
    columns->setLayoutDirection(Qt::RightToLeft);
    columns->setStyleSheet(QStringLiteral("background: %1;").arg(tokens::paneBg.name()));
    auto *columnLine = new QHBoxLayout(columns);
    columnLine->setContentsMargins(tokens::panePaddingH, 0, tokens::panePaddingH, 6);
    columnLine->setSpacing(10);
    headProcess_ = headButton(QStringLiteral("العملية"),
                              [this]() { sortByColumn(processes::SortKey::Name); });
    headProcess_->setObjectName(QStringLiteral("headProcess"));
    headMemory_ = headButton(QStringLiteral("الذاكرة"),
                             [this]() { sortByColumn(processes::SortKey::Memory); });
    headMemory_->setObjectName(QStringLiteral("headMemory"));
    headMemory_->setFixedWidth(tokens::columnData);
    headCpu_ = headButton(QStringLiteral("المعالج"),
                          [this]() { sortByColumn(processes::SortKey::Cpu); });
    headCpu_->setObjectName(QStringLiteral("headCpu"));
    headCpu_->setFixedWidth(tokens::columnData);
    columnLine->addWidget(headProcess_, 1);
    columnLine->addSpacing(tokens::columnGap);
    columnLine->addWidget(headMemory_, 0);
    columnLine->addSpacing(tokens::columnGap);
    columnLine->addWidget(headCpu_, 0);
    columnLine->addSpacing(tokens::columnGap);
    auto *buttonSpacer = new QWidget();
    buttonSpacer->setFixedWidth(tokens::columnButton);
    columnLine->addWidget(buttonSpacer, 0);
    outer->addWidget(columns);

    // ---- the filter, because a real machine has hundreds of rows -----------
    auto *filterRow = new QWidget();
    filterRow->setLayoutDirection(Qt::RightToLeft);
    filterRow->setStyleSheet(QStringLiteral("background: %1;").arg(tokens::paneBg.name()));
    auto *filterLine = new QHBoxLayout(filterRow);
    filterLine->setContentsMargins(tokens::panePaddingH, 0, tokens::panePaddingH,
                                   tokens::filterGap);
    filter_ = new QLineEdit();
    filter_->setObjectName(QStringLiteral("filterField"));
    filter_->setPlaceholderText(QStringLiteral("دوّر على عملية بالاسم أو الأمر"));
    filter_->setFont(theme::arabicFont(tokens::fontRowDesc));
    filter_->setLayoutDirection(Qt::RightToLeft);
    // AlignAbsolute, because plain AlignRight mirrors to the visual left under an
    // RTL layout, which put the caret at the wrong end of the one field a person
    // types in.
    filter_->setAlignment(Qt::AlignRight | Qt::AlignVCenter | Qt::AlignAbsolute);
    filter_->setFixedHeight(tokens::filterHeight);
    filter_->setStyleSheet(sakhr::pane::inputChrome());
    filter_->setClearButtonEnabled(true);
    connect(filter_, &QLineEdit::textChanged, this, [this]() { refilter(); });
    filterLine->addWidget(filter_);
    outer->addWidget(filterRow);
    outer->addWidget(divider());

    outer->addWidget(rowScroller(&list_), 1);

    status_ = text(QString(), tokens::fontNote, tokens::noteText);
    status_->setWordWrap(true);
    status_->setAlignment(Qt::AlignRight | Qt::AlignVCenter | Qt::AlignAbsolute);
    status_->setContentsMargins(tokens::panePaddingH, 6, tokens::panePaddingH, 8);
    outer->addWidget(status_);
}

void TaskWindow::setProcRoot(const QString &root)
{
    procRoot_ = root;
    previous_ = processes::Snapshot();
    samples_ = 0;
    refresh();
}

QString TaskWindow::memoryText(qint64 bytes) const
{
    if (bytes < 0)
        return QStringLiteral("مش معروف");
    const bool arabicDigits = settings_.arabicDigits();
    if (bytes >= 1024LL * 1024 * 1024) {
        const int tenths = static_cast<int>((bytes / (1024.0 * 1024.0 * 1024.0)) * 10);
        return tenthsText(tenths, arabicDigits) + QStringLiteral(" ج.ب");
    }
    if (bytes >= 1024 * 1024) {
        const int tenths = static_cast<int>((bytes / (1024.0 * 1024.0)) * 10);
        return tenthsText(tenths, arabicDigits) + QStringLiteral(" م.ب");
    }
    return arabic::digits(static_cast<int>(bytes / 1024), arabicDigits) + QStringLiteral(" ك.ب");
}

QString TaskWindow::cpuText(double percent) const
{
    if (percent < 0)
        return QStringLiteral("—");
    const int tenths = static_cast<int>(percent * 10);
    // The Arabic percent sign beside Arabic-Indic digits; a Latin sign next to
    // them is a mixture, not a number.
    return tenthsText(tenths, settings_.arabicDigits())
           + (settings_.arabicDigits() ? QStringLiteral("٪") : QStringLiteral("%"));
}

int TaskWindow::refresh()
{
    processes::Snapshot now = processes::read(procRoot_);
    if (!now.read) {
        clearRows();
        all_.clear();
        rows_.clear();
        setStatus(QStringLiteral("معرفتش أقرا /proc، فمفيش قايمة عمليات."));
        return 0;
    }
    if (previous_.read && previous_.totalTicks >= 0 && now.totalTicks >= 0)
        processes::applyCpuPercent(previous_, &now);
    previous_ = now;
    ++samples_;

    all_ = now.processes;
    refilter();
    return rows_.size();
}

void TaskWindow::refilter()
{
    rows_.clear();
    const QString needle = filter_ ? filter_->text().trimmed() : QString();
    for (const processes::Process &process : all_) {
        if (!needle.isEmpty() && !process.name.contains(needle, Qt::CaseInsensitive)
            && !process.command.contains(needle, Qt::CaseInsensitive))
            continue;
        rows_.append(process);
    }
    processes::sortBy(&rows_, sortKey_, sortDescending_);
    markSortedColumn();
    renderRows();
    setStatus(statusLine());
}

QString TaskWindow::sortText() const
{
    QString column;
    switch (sortKey_) {
    case processes::SortKey::Cpu:
        column = QStringLiteral("المعالج");
        break;
    case processes::SortKey::Memory:
        column = QStringLiteral("الذاكرة");
        break;
    case processes::SortKey::Name:
        column = QStringLiteral("الاسم");
        break;
    case processes::SortKey::Pid:
        column = QStringLiteral("الرقم");
        break;
    }
    const QString direction =
        sortKey_ == processes::SortKey::Name
            ? (sortDescending_ ? QStringLiteral("من الآخر للأول") : QStringLiteral("أبجدي"))
            : (sortDescending_ ? QStringLiteral("الأكبر الأول") : QStringLiteral("الأصغر الأول"));
    return column + QStringLiteral("، ") + direction;
}

QString TaskWindow::statusLine() const
{
    const auto counted = [this](int number) {
        return arabic::counted(number, arabic::Counted{QStringLiteral("عملية واحدة"),
                                                       QStringLiteral("عمليتان"),
                                                       QStringLiteral("عمليات"),
                                                       QStringLiteral("عملية"),
                                                       QStringLiteral("عملية")},
                                settings_.arabicDigits());
    };
    const int shown = rows_.size();
    const int total = all_.size();
    // While a filter is on, the footer always carries both numbers: a filtered
    // list that reports its own count as the whole is a lie of omission, and the
    // case that bites is the filter that happens to match everything.
    const bool filtering = filter_ && !filter_->text().trimmed().isEmpty();
    QString line;
    if (!filtering)
        line = counted(total);
    else if (shown == 0)
        line = QStringLiteral("مفيش عملية بالاسم أو الأمر ده · ") + counted(total)
               + QStringLiteral(" في القايمة");
    else
        line = arabic::digits(shown, settings_.arabicDigits()) + QStringLiteral(" من ")
               + counted(total);
    line += QStringLiteral(" · الترتيب: ") + sortText();

    if (samples_ < 2)
        line += QStringLiteral(" · المعالج لسه مش معروف لحد ما تاخد قراية تانية.");
    int unknownMemory = 0;
    for (const processes::Process &process : rows_)
        if (process.rssBytes < 0)
            ++unknownMemory;
    if (unknownMemory > 0)
        line += QStringLiteral(" · ") + counted(unknownMemory)
                + QStringLiteral(" مش معروف ذاكرتها.");
    return line;
}

void TaskWindow::markSortedColumn()
{
    // An arrow beside the sorted heading, pointing the way the list runs, and
    // nothing but weight on the others. An underline would read as a link.
    const auto mark = [this](QLabel *button, processes::SortKey key, const QString &words) {
        if (!button)
            return;
        const bool sorted = key == sortKey_;
        button->setText(sorted ? words + (sortDescending_ ? QStringLiteral(" ▼")
                                                          : QStringLiteral(" ▲"))
                               : words);
        button->setFont(theme::arabicFont(tokens::fontNote,
                                          sorted ? QFont::Bold : QFont::DemiBold));
        QPalette palette = button->palette();
        palette.setColor(QPalette::WindowText, sorted ? tokens::rowLabel : tokens::rowDesc);
        button->setPalette(palette);
    };
    mark(headProcess_, processes::SortKey::Name, QStringLiteral("العملية"));
    mark(headMemory_, processes::SortKey::Memory, QStringLiteral("الذاكرة"));
    mark(headCpu_, processes::SortKey::Cpu, QStringLiteral("المعالج"));
}

void TaskWindow::sortByColumn(processes::SortKey key)
{
    if (key == sortKey_) {
        sortDescending_ = !sortDescending_;
    } else {
        sortKey_ = key;
        // A name reads best from the start; a number reads best from the top.
        sortDescending_ = key != processes::SortKey::Name;
    }
    refilter();
}

void TaskWindow::setFilterText(const QString &text)
{
    if (!filter_)
        return;
    filter_->setText(text);
    refilter();
}

void TaskWindow::clearRows()
{
    if (!list_)
        return;
    while (list_->count() > 1) {
        QLayoutItem *item = list_->takeAt(0);
        if (item->widget()) {
            // Hide now, delete when the loop is free: a row deleted later is
            // still a row on the screen for one frame, and a filter that redraws
            // would show the old rows under the new ones.
            item->widget()->hide();
            item->widget()->deleteLater();
        }
        delete item;
    }
}

void TaskWindow::renderRows()
{
    clearRows();
    if (!list_)
        return;
    for (int i = 0; i < rows_.size(); ++i) {
        const processes::Process &process = rows_.at(i);
        auto *row = new QWidget;
        row->setLayoutDirection(Qt::RightToLeft);
        row->setStyleSheet(QStringLiteral("background: %1;").arg(tokens::paneBg.name()));
        auto *line = new QHBoxLayout(row);
        line->setContentsMargins(0, tokens::rowPaddingV, 0, tokens::rowPaddingV);
        line->setSpacing(10);

        QString shownCommand = process.command;
        if (shownCommand.size() > 48)
            shownCommand = shownCommand.left(47) + QStringLiteral("…");
        const QString detail = shownCommand.isEmpty()
                                   ? QStringLiteral("عملية نظام · %1")
                                         .arg(arabic::digits(process.pid,
                                                             settings_.arabicDigits()))
                                   : ltr(shownCommand);
        // One cell, two lines of rich text: the name and the command under it.
        // A nested layout kept its children at their own width, so the name sat
        // in the middle of its column instead of at the right edge under its
        // heading. A single label with the same stretch as the heading cannot
        // drift from it.
        auto *cell = new QLabel;
        cell->setObjectName(QStringLiteral("rowCell"));
        cell->setTextFormat(Qt::RichText);
        cell->setText(QStringLiteral("<div dir=\"rtl\"><span style=\"font-size:%1px;"
                                     "font-weight:600;color:%2\">%3</span><br/>"
                                     "<span style=\"font-size:%4px;color:%5\">%6</span></div>")
                          .arg(QString::number(tokens::fontRowLabel),
                               tokens::rowLabel.name(),
                               process.name.toHtmlEscaped(),
                               QString::number(tokens::fontRowDesc),
                               tokens::rowDesc.name(),
                               detail.toHtmlEscaped()));
        cell->setAlignment(sakhr::ui::rightMiddle());
        cell->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        line->addWidget(cell, 1);

        auto *memory = text(memoryText(process.rssBytes), tokens::fontRowDesc, tokens::rowDesc);
        memory->setFixedWidth(tokens::columnData);
        memory->setAlignment(sakhr::ui::rightMiddle());
        line->addSpacing(tokens::columnGap);
        line->addWidget(memory, 0);

        auto *cpu = text(cpuText(process.cpuPercent), tokens::fontRowDesc, tokens::rowDesc);
        cpu->setFixedWidth(tokens::columnData);
        cpu->setAlignment(sakhr::ui::rightMiddle());
        line->addSpacing(tokens::columnGap);
        line->addWidget(cpu, 0);

        const QString guarded = protectedReason(process);
        auto *end = new QPushButton(guarded.isEmpty() ? QStringLiteral("إنهاء")
                                                      : QStringLiteral("محمية"));
        line->addSpacing(tokens::columnGap);
        end->setMinimumWidth(tokens::columnButton);
        end->setFont(theme::arabicFont(tokens::fontRowDesc));
        end->setCursor(Qt::PointingHandCursor);
        end->setStyleSheet(sakhr::pane::buttonChrome());
        line->addWidget(end, 0, Qt::AlignVCenter);
        if (guarded.isEmpty()) {
            connect(end, &QPushButton::clicked, this, [this, i]() { endRow(i); });
        } else {
            // Not a destructive button: it opens the sentence that says why.
            end->setStyleSheet(sakhr::pane::buttonChrome());
            end->setToolTip(guarded);
            connect(end, &QPushButton::clicked, this, [this, i]() { showGuarded(i); });
        }

        list_->insertWidget(list_->count() - 1, row);
        // Shown as it is added: the old rows are hidden at once, so a row that
        // waits for the event loop to appear leaves a gap on the screen.
        row->show();
        if (i + 1 < rows_.size())
            list_->insertWidget(list_->count() - 1, divider());
    }
}

void TaskWindow::setStatus(const QString &text)
{
    if (status_)
        status_->setText(text);
}

int TaskWindow::rowCount() const
{
    return rows_.size();
}

QString TaskWindow::headerText() const
{
    return QStringList{headProcess_ ? headProcess_->text() : QString(),
                       headMemory_ ? headMemory_->text() : QString(),
                       headCpu_ ? headCpu_->text() : QString()}
        .join(QStringLiteral(" | "));
}

QString TaskWindow::rowText(int index) const
{
    if (index < 0 || index >= rows_.size())
        return QString();
    const processes::Process &process = rows_.at(index);
    return QStringList{process.name, memoryText(process.rssBytes), cpuText(process.cpuPercent)}
        .join(QStringLiteral(" | "));
}

QString TaskWindow::statusText() const
{
    return status_ ? status_->text() : QString();
}

QWidget *TaskWindow::confirmCard(int index)
{
    const processes::Process process = rows_.at(index);
    auto *card = new QWidget;
    card->setLayoutDirection(Qt::RightToLeft);
    card->setStyleSheet(QStringLiteral("QWidget#confirmCard { background: %1; border: 1px solid %2;"
                                       " border-radius: 8px; }")
                            .arg(tokens::paneBg.name(), tokens::fieldBorder.name()));
    card->setObjectName(QStringLiteral("confirmCard"));
    // Wide enough for the facts line to stay one line: a wrapped «شغالة على»
    // reads as a broken sentence.
    card->setMinimumWidth(380);
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(10);
    auto *title = new QLabel(QStringLiteral("تنهي العملية؟"));
    title->setFont(theme::arabicFont(14, QFont::DemiBold));
    title->setStyleSheet(QStringLiteral("background: transparent; border: none;"));
    title->setAlignment(sakhr::ui::rightMiddle());
    layout->addWidget(title);
    const QStringList lines = confirmText(index).split(QLatin1Char('\n'));
    auto *facts = new QLabel(lines.value(0));
    facts->setFont(theme::arabicFont(tokens::fontRowDesc, QFont::DemiBold));
    facts->setWordWrap(true);
    facts->setStyleSheet(QStringLiteral("background: transparent; border: none;"));
    facts->setAlignment(sakhr::ui::rightMiddle());
    layout->addWidget(facts);
    auto *body = new QLabel(lines.value(1));
    body->setFont(theme::arabicFont(tokens::fontRowDesc));
    body->setWordWrap(true);
    body->setStyleSheet(QStringLiteral("background: transparent; border: none;"));
    body->setAlignment(sakhr::ui::rightMiddle());
    layout->addWidget(body);
    auto *buttons = new QHBoxLayout();
    buttons->setSpacing(8);
    auto *go = new QPushButton(QStringLiteral("إنهاء"));
    auto *cancel = new QPushButton(QStringLiteral("إلغاء"));
    for (QPushButton *button : {go, cancel}) {
        button->setFont(theme::arabicFont(tokens::fontRowDesc));
        button->setCursor(Qt::PointingHandCursor);
        button->setMinimumWidth(72);
        button->setStyleSheet(sakhr::pane::buttonChrome());
    }
    go->setFont(theme::arabicFont(tokens::fontRowDesc, QFont::DemiBold));
    go->setStyleSheet(sakhr::pane::destructiveButtonChrome());
    // Enter is what a hand does without looking, so Enter must mean «إلغاء»:
    // ending a process takes a deliberate move, not a stray keypress.
    cancel->setDefault(true);
    cancel->setFocus(Qt::OtherFocusReason);
    // And again once the card is on screen: a focus set on a widget that is not
    // shown yet is a wish, not a focus.
    QTimer::singleShot(0, cancel, [cancel]() { cancel->setFocus(Qt::OtherFocusReason); });
    buttons->addStretch(1);
    buttons->addWidget(go);
    buttons->addWidget(cancel);
    layout->addLayout(buttons);
    connect(go, &QPushButton::clicked, card, [this, index]() {
        if (QWidget *parent = qobject_cast<QWidget *>(sender()->parent())) {
            if (parent->objectName() == QLatin1String("confirmCard"))
                parent->hide();
        }
        endRow(index, false);
    });
    connect(cancel, &QPushButton::clicked, card, [this, card]() {
        card->hide();
        setStatus(QStringLiteral("اتلغى، ومفيش حاجة اتغيرت."));
    });
    return card;
}

void TaskWindow::previewConfirm(int index)
{
    if (index < 0 || index >= rows_.size() || !contentArea())
        return;
    auto *scrim = new QWidget(contentArea());
    scrim->setObjectName(QStringLiteral("confirmScrim"));
    scrim->setStyleSheet(QStringLiteral("background: rgba(0, 0, 0, 70);"));
    scrim->setGeometry(contentArea()->rect());
    scrim->show();
    QWidget *card = confirmCard(index);
    card->setParent(contentArea());
    card->setFixedWidth(420);
    card->adjustSize();
    const QRect area = contentArea()->rect();
    card->move(area.center() - QPoint(card->width() / 2, card->height() / 2));
    card->show();
    card->raise();
}

QString TaskWindow::confirmText(int index) const
{
    if (index < 0 || index >= rows_.size())
        return QString();
    const processes::Process &process = rows_.at(index);
    // The facts sit on their own line, so a Latin process name never lands in
    // the middle of an Arabic sentence: name · pid · memory, then the sentence.
    QString facts = QString(QChar(0x200F)) + process.name + QStringLiteral(" · رقم ")
                    + arabic::digits(process.pid, settings_.arabicDigits());
    facts += process.rssBytes >= 0
                 ? QStringLiteral(" · شغالة على %1").arg(memoryText(process.rssBytes))
                 : QStringLiteral(" · ذاكرتها مش معروفة");
    return facts + QLatin1Char('\n') + QStringLiteral("أي شغل مش محفوظ فيها هيتضيع.");
}

QString TaskWindow::protectedReason(const processes::Process &process) const
{
    if (process.pid == 1)
        return QStringLiteral("دي أول عملية في النظام، وإنهاؤها بيوقف كل حاجة.");
    if (process.pid == QCoreApplication::applicationPid())
        return QStringLiteral("ده مدير المهام نفسه.");
    if (process.name == QLatin1String("Xorg") || process.name == QLatin1String("Xwayland"))
        return QStringLiteral("ده خادم الرسومات اللي الديسكتوب شغال عليه.");
    if (process.name == QLatin1String("sakhr-session")
        || process.name == QLatin1String("sakhr-shell"))
        return QStringLiteral("دي جلسة صخر نفسها.");
    return QString();
}

QWidget *TaskWindow::guardedCard(int index)
{
    const processes::Process process = rows_.at(index);
    auto *card = new QWidget;
    card->setObjectName(QStringLiteral("guardedCard"));
    card->setLayoutDirection(Qt::RightToLeft);
    card->setStyleSheet(QStringLiteral("QWidget#guardedCard { background: %1; border: 1px solid %2;"
                                       " border-radius: 8px; }")
                            .arg(tokens::paneBg.name(), tokens::fieldBorder.name()));
    card->setMinimumWidth(380);
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(10);
    auto *title = new QLabel(QStringLiteral("محمية"));
    title->setFont(theme::arabicFont(14, QFont::DemiBold));
    title->setStyleSheet(QStringLiteral("background: transparent; border: none;"));
    title->setAlignment(sakhr::ui::rightMiddle());
    layout->addWidget(title);
    auto *facts = new QLabel(process.name + QStringLiteral(" · رقم ")
                             + arabic::digits(process.pid, settings_.arabicDigits()));
    facts->setFont(theme::arabicFont(tokens::fontRowDesc, QFont::DemiBold));
    facts->setStyleSheet(QStringLiteral("background: transparent; border: none;"));
    facts->setAlignment(sakhr::ui::rightMiddle());
    layout->addWidget(facts);
    auto *body = new QLabel(protectedReason(process)
                            + QStringLiteral(" مش هقدر أنهيها من هنا."));
    body->setFont(theme::arabicFont(tokens::fontRowDesc));
    body->setWordWrap(true);
    body->setStyleSheet(QStringLiteral("background: transparent; border: none;"));
    body->setAlignment(sakhr::ui::rightMiddle());
    layout->addWidget(body);
    auto *buttons = new QHBoxLayout();
    auto *close = new QPushButton(QStringLiteral("تمام"));
    close->setFont(theme::arabicFont(tokens::fontRowDesc));
    close->setCursor(Qt::PointingHandCursor);
    close->setMinimumWidth(72);
    close->setStyleSheet(sakhr::pane::buttonChrome());
    close->setDefault(true);
    buttons->addStretch(1);
    buttons->addWidget(close);
    layout->addLayout(buttons);
    connect(close, &QPushButton::clicked, card, [card]() { card->hide(); });
    return card;
}

void TaskWindow::showGuarded(int index)
{
    if (index < 0 || index >= rows_.size() || !contentArea())
        return;
    auto *scrim = new QWidget(contentArea());
    scrim->setObjectName(QStringLiteral("guardedScrim"));
    scrim->setStyleSheet(QStringLiteral("background: rgba(0, 0, 0, 70);"));
    scrim->setGeometry(contentArea()->rect());
    scrim->show();
    QWidget *card = guardedCard(index);
    card->setParent(contentArea());
    card->adjustSize();
    const QRect area = contentArea()->rect();
    card->move(area.center() - QPoint(card->width() / 2, card->height() / 2));
    card->show();
    card->raise();
}

bool TaskWindow::endRow(int index, bool ask)
{
    if (index < 0 || index >= rows_.size())
        return false;
    const processes::Process process = rows_.at(index);
    // The guard is here as well as on the button: a row that must not end cannot
    // end, whatever called it.
    const QString guarded = protectedReason(process);
    if (!guarded.isEmpty()) {
        setStatus(guarded + QStringLiteral(" مش هقدر أنهيها من هنا."));
        return false;
    }
    if (ask) {
        QDialog confirm(this);
        confirm.setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
        confirm.setAttribute(Qt::WA_TranslucentBackground);
        confirm.setLayoutDirection(Qt::RightToLeft);
        confirm.setModal(true);
        auto *layout = new QVBoxLayout(&confirm);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->addWidget(confirmCard(index));
        if (confirm.exec() != QDialog::Accepted) {
            setStatus(QStringLiteral("اتلغى، ومفيش حاجة اتغيرت."));
            return false;
        }
    }

    setStatus(QStringLiteral("بنسأل %1 تقف…").arg(process.name));
    const processes::EndResult result = processes::endProcess(process.pid, process.name);
    refresh();
    setStatus(result.words);
    return result.ended;
}

} // namespace sakhr::taskmanager
