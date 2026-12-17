#include "LearnTab.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

#include <QAbstractItemView>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QFontMetrics>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHideEvent>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QRandomGenerator>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSlider>
#include <QStyle>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

#include "VisualCanvas.h"
#include "core/ArrayGenerator.h"
#include "core/algorithms/AlgorithmRegistry.h"
#include "renderers/BarRenderer.h"

namespace {

QString qs(std::string_view sv) {
    return QString::fromUtf8(sv.data(), static_cast<qsizetype>(sv.size()));
}

class RankedTableItem final : public QTableWidgetItem {
public:
    RankedTableItem(const QString& text, double rank) : QTableWidgetItem(text) {
        setData(Qt::UserRole, rank);
    }

    bool operator<(const QTableWidgetItem& other) const override {
        const QVariant a = data(Qt::UserRole);
        const QVariant b = other.data(Qt::UserRole);
        if (a.isValid() && b.isValid()) {
            const double da = a.toDouble();
            const double db = b.toDouble();
            if (da != db) return da < db;
        }
        return QTableWidgetItem::operator<(other);
    }
};

double timeComplexityRank(std::string_view c) {
    const QString s = qs(c);
    if (s == QStringLiteral("O(n)")) return 1.0;
    if (s.contains(QStringLiteral("n + k"))) return 1.3;
    if (s.contains(QStringLiteral("d · (n + b)"))) return 1.6;
    if (s == QStringLiteral("O(n log n)")) return 2.0;
    if (s.contains(QStringLiteral("log²"))) return 2.5;
    if (s.contains(QStringLiteral("n^1.3"))) return 3.0;
    if (s.contains(QStringLiteral("2ᵖ"))) return 3.6;
    if (s.contains(QStringLiteral("n²"))) return 4.0;
    return 5.0;
}

double memoryComplexityRank(std::string_view m) {
    const QString s = qs(m);
    if (s == QStringLiteral("O(1)")) return 1.0;
    if (s == QStringLiteral("O(log n)")) return 2.0;
    if (s == QStringLiteral("O(n)")) return 3.0;
    if (s.contains(QStringLiteral("n + b"))) return 3.4;
    if (s.contains(QStringLiteral("n + k"))) return 3.8;
    return 4.0;
}

QString categoryNameRu(sortlab::AlgorithmCategory cat) {
    switch (cat) {
        case sortlab::AlgorithmCategory::Quadratic:
            return QStringLiteral("Квадратичный");
        case sortlab::AlgorithmCategory::Logarithmic:
            return QStringLiteral("Логарифмический");
        case sortlab::AlgorithmCategory::NonComparison:
            return QStringLiteral("Без сравнений");
        case sortlab::AlgorithmCategory::Hybrid:
            return QStringLiteral("Гибридный");
        case sortlab::AlgorithmCategory::Baseline:
            return QStringLiteral("Эталон C++ STL");
    }
    return QStringLiteral("Другой");
}

QString shortNavName(const sortlab::ISortAlgorithm* algo) {
    if (algo->id() == "parallel_merge") {
        return QStringLiteral("Параллельная слиянием (PMerge)");
    }
    return qs(algo->name());
}

QString numberCodeLines(std::string_view code) {
    const QStringList lines = qs(code).split(QLatin1Char('\n'));
    QString out;
    for (int i = 0; i < lines.size(); ++i) {
        out += QStringLiteral("%1  %2").arg(i + 1, 2).arg(lines[i]);
        if (i + 1 < lines.size()) out += QLatin1Char('\n');
    }
    return out;
}

QByteArray readDataPayload(const QString& fileName) {
    // 1. External `data/<fileName>` next to SortLab.exe (per AGENTS.md)
    const QString appDir = QCoreApplication::applicationDirPath();
    if (!appDir.isEmpty()) {
        QFile extFile(QDir(appDir).filePath(QStringLiteral("data/") + fileName));
        if (extFile.exists() && extFile.open(QIODevice::ReadOnly)) {
            const QByteArray raw = extFile.readAll();
            QJsonParseError err{};
            const QJsonDocument doc = QJsonDocument::fromJson(raw, &err);
            if (err.error == QJsonParseError::NoError && doc.isObject()) {
                return raw;
            }
        }
    }

    // 2. Fallback to embedded Qt resource `:/data/<fileName>`
    QFile resFile(QStringLiteral(":/data/") + fileName);
    if (resFile.open(QIODevice::ReadOnly)) {
        return resFile.readAll();
    }
    return {};
}

QFrame* makeInfoBadgeCard(const QString& title, QLabel** outValue, QWidget* parent) {
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("metricCard"));
    auto* lay = new QVBoxLayout(card);
    lay->setContentsMargins(10, 6, 10, 6);
    lay->setSpacing(2);
    auto* t = new QLabel(title, card);
    t->setObjectName(QStringLiteral("metricTitle"));
    auto* v = new QLabel(QStringLiteral("-"), card);
    QFont vf = v->font();
    vf.setPointSize(11);
    vf.setBold(true);
    v->setFont(vf);
    lay->addWidget(t);
    lay->addWidget(v);
    if (outValue != nullptr) *outValue = v;
    return card;
}

// "Guess the algorithm": visually distinguishable pool and short descriptions of each
// algorithm's animation "handwriting" (revealed only after the answer).
struct GuessSignature {
    const char* id;
    const char* text;
};

constexpr std::array<GuessSignature, 10> kGuessPool{{
    {"bubble", "Соседние элементы сравниваются парами, самые большие «всплывают» к правому краю; "
               "отсортированный хвост справа растёт на один элемент за проход, обменов очень много."},
    {"selection", "Длинный просмотр неотсортированной части в поисках минимума, затем один обмен; "
                  "отсортированный префикс растёт слева, а обменов совсем немного."},
    {"insertion", "Отсортированный префикс слева; очередной элемент сдвигается влево, пока не найдёт "
                  "своё место, — как раскладка карт в руке."},
    {"merge", "Работа идёт блоками: значения переписываются во вспомогательный буфер и обратно, "
              "размер упорядоченных блоков удваивается; почти нет обменов, только записи."},
    {"quick", "Выбирается опорный элемент, массив делится на «меньше» и «больше», диапазоны "
              "быстро сужаются рекурсивно; обмены идут с обоих концов навстречу друг другу."},
    {"heap", "Сначала массив перестраивается в кучу, затем максимум уходит в конец; элементы "
             "«прыгают» далеко по индексам (i → 2i+1), картина выглядит хаотичной до самого финала."},
    {"cocktail", "Как пузырёк, но проходы идут туда и обратно: отсортированные участки растут "
                 "одновременно с левого и правого краёв."},
    {"gnome", "Единственный «гном» идёт вперёд, при нарушении порядка меняет пару и шагает назад, "
              "затем снова вперёд: курсор постоянно качается на месте."},
    {"shell", "Сначала сравниваются и переставляются элементы на большом расстоянии, шаг (gap) "
              "постепенно уменьшается до 1; массив «грубо» упорядочивается, финал — почти вставки."},
    {"radix", "Почти нет сравнений элементов: массив перезаписывается целиком проход за проходом "
              "по разрядам числа, порядок проявляется только в самых последних проходах."},
}};

const char* guessSignatureFor(const std::string& id) {
    for (const GuessSignature& s : kGuessPool) {
        if (id == s.id) return s.text;
    }
    return "";
}

void repolish(QWidget* w) {
    if (w == nullptr) return;
    w->style()->unpolish(w);
    w->style()->polish(w);
    w->update();
}

}  // namespace

LearnTab::LearnTab(QWidget* parent)
    : QWidget(parent), guessRenderer_(std::make_unique<BarRenderer>()) {
    loadExternalOrEmbeddedData();
    guessTimer_.setInterval(16);
    connect(&guessTimer_, &QTimer::timeout, this, &LearnTab::onGuessTick);
    buildUi();

    rebuildGuideList();
    populateMatrixTable();
    rebuildQuizDots();
    refreshQuizView();
    guessNewRound();
    guessSetPlaying(false);
}

LearnTab::~LearnTab() {
    guessTimer_.stop();
    guessTimer_.disconnect(this);
    if (guessCanvas_ != nullptr) {
        guessCanvas_->setLog(nullptr);
        guessCanvas_->setRenderer(nullptr);
    }
}

void LearnTab::pauseGuess() {
    guessSetPlaying(false);
}

void LearnTab::hideEvent(QHideEvent* event) {
    pauseGuess();
    QWidget::hideEvent(event);
}

void LearnTab::loadExternalOrEmbeddedData() {
    guideById_.clear();
    questions_.clear();
    guideJsonLoaded_ = false;
    quizJsonLoaded_ = false;

    // 1. Algorithm reference guide
    {
        const QByteArray raw = readDataPayload(QStringLiteral("algorithms_guide.json"));
        const QJsonDocument doc = QJsonDocument::fromJson(raw);
        if (doc.isObject()) {
            const QJsonArray arr = doc.object().value(QStringLiteral("algorithms")).toArray();
            for (const QJsonValue& val : arr) {
                if (!val.isObject()) continue;
                const QJsonObject obj = val.toObject();
                const std::string id = obj.value(QStringLiteral("id")).toString().toStdString();
                if (id.empty()) continue;

                AlgoGuideData d;
                d.typeLabel = obj.value(QStringLiteral("typeLabel")).toString();
                d.adaptive = obj.value(QStringLiteral("adaptive")).toString();
                d.adaptiveNote = obj.value(QStringLiteral("adaptiveNote")).toString();
                d.idea = obj.value(QStringLiteral("idea")).toString();
                for (const QJsonValue& p : obj.value(QStringLiteral("pros")).toArray()) {
                    d.pros.push_back(p.toString());
                }
                for (const QJsonValue& c : obj.value(QStringLiteral("cons")).toArray()) {
                    d.cons.push_back(c.toString());
                }
                d.whenToUse = obj.value(QStringLiteral("whenToUse")).toString();
                guideById_[id] = std::move(d);
            }
            guideJsonLoaded_ = !guideById_.empty();
        }
    }

    // 2. Quiz question bank
    {
        const QByteArray raw = readDataPayload(QStringLiteral("quiz_questions.json"));
        const QJsonDocument doc = QJsonDocument::fromJson(raw);
        if (doc.isObject()) {
            const QJsonArray arr = doc.object().value(QStringLiteral("questions")).toArray();
            for (const QJsonValue& val : arr) {
                if (!val.isObject()) continue;
                const QJsonObject obj = val.toObject();
                const QJsonArray opts = obj.value(QStringLiteral("options")).toArray();
                if (opts.size() < 4) continue;

                QuizQuestion q;
                q.topic = obj.value(QStringLiteral("topic")).toString();
                q.question = obj.value(QStringLiteral("question")).toString();
                for (int i = 0; i < 4; ++i) {
                    q.options[static_cast<std::size_t>(i)] = opts.at(i).toString();
                }
                q.correctIndex = std::clamp(obj.value(QStringLiteral("correctIndex")).toInt(0), 0, 3);
                q.explanation = obj.value(QStringLiteral("explanation")).toString();
                questions_.push_back(std::move(q));
            }
            quizJsonLoaded_ = !questions_.empty();
        }
    }

    quizStates_.assign(questions_.size(), QuizAnswerState{});
    currentQuizIndex_ = 0;
}

LearnTab::AlgoGuideData LearnTab::guideFor(const std::string& id) const {
    if (auto it = guideById_.find(id); it != guideById_.end()) {
        return it->second;
    }
    AlgoGuideData fallback;
    fallback.typeLabel = QStringLiteral("Сравнениями");
    fallback.adaptive = QStringLiteral("Нет");
    fallback.adaptiveNote = QStringLiteral("Стандартная асимптотика без специальной адаптации.");
    fallback.idea = QStringLiteral("Алгоритм сортировки из реестра SortLab.");
    fallback.whenToUse = QStringLiteral("См. характеристики сложности и памяти.");
    return fallback;
}

void LearnTab::setThemePalette(const ThemePalette& palette) {
    palette_ = palette;
    if (!currentAlgoId_.empty()) {
        updateGuideDetails(currentAlgoId_);
    }
    populateMatrixTable();
    refreshQuizView();
    if (guessCanvas_ != nullptr) guessCanvas_->setThemePalette(palette);
    guessRefresh();
}

void LearnTab::buildUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(8, 8, 8, 8);
    root->setSpacing(6);

    subTabs_ = new QTabWidget(this);
    subTabs_->addTab(buildGuideSubTab(), QStringLiteral("Справочник алгоритмов"));
    subTabs_->addTab(buildMatrixSubTab(), QStringLiteral("Сравнительная матрица"));
    subTabs_->addTab(buildQuizSubTab(), QStringLiteral("Мини-тест (самопроверка)"));
    subTabs_->addTab(buildGuessSubTab(), QStringLiteral("Угадай алгоритм"));
    connect(subTabs_, &QTabWidget::currentChanged, this, [this](int index) {
        if (index != 3) pauseGuess();
    });
    root->addWidget(subTabs_, 1);
}

QWidget* LearnTab::buildGuideSubTab() {
    auto* page = new QWidget(this);
    auto* root = new QHBoxLayout(page);
    root->setContentsMargins(8, 8, 8, 8);
    root->setSpacing(10);

    // Left column: filter + algorithm list
    auto* leftCol = new QWidget(page);
    leftCol->setFixedWidth(298);
    auto* leftLay = new QVBoxLayout(leftCol);
    leftLay->setContentsMargins(0, 0, 0, 0);
    leftLay->setSpacing(6);

    searchEdit_ = new QLineEdit(leftCol);
    searchEdit_->setPlaceholderText(QStringLiteral("Поиск алгоритма по названию или ID…"));
    searchEdit_->setClearButtonEnabled(true);
    connect(searchEdit_, &QLineEdit::textChanged, this, &LearnTab::onFilterChanged);
    leftLay->addWidget(searchEdit_);

    categoryCombo_ = new QComboBox(leftCol);
    categoryCombo_->addItem(QStringLiteral("Все категории (17)"), -1);
    categoryCombo_->addItem(QStringLiteral("Квадратичные"),
                            static_cast<int>(sortlab::AlgorithmCategory::Quadratic));
    categoryCombo_->addItem(QStringLiteral("Логарифмические"),
                            static_cast<int>(sortlab::AlgorithmCategory::Logarithmic));
    categoryCombo_->addItem(QStringLiteral("Без сравнений"),
                            static_cast<int>(sortlab::AlgorithmCategory::NonComparison));
    categoryCombo_->addItem(QStringLiteral("Гибридные"),
                            static_cast<int>(sortlab::AlgorithmCategory::Hybrid));
    categoryCombo_->addItem(QStringLiteral("Эталоны C++ STL"),
                            static_cast<int>(sortlab::AlgorithmCategory::Baseline));
    connect(categoryCombo_, &QComboBox::currentIndexChanged, this, &LearnTab::onFilterChanged);
    leftLay->addWidget(categoryCombo_);

    algoList_ = new QListWidget(leftCol);
    algoList_->setObjectName(QStringLiteral("algoNavList"));
    algoList_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    connect(algoList_, &QListWidget::currentRowChanged, this, &LearnTab::onGuideSelectionChanged);
    leftLay->addWidget(algoList_, 1);

    root->addWidget(leftCol);

    // Right column: detail card
    auto* rightCol = new QWidget(page);
    auto* rightLay = new QVBoxLayout(rightCol);
    rightLay->setContentsMargins(0, 0, 0, 0);
    rightLay->setSpacing(8);

    // 1. Header bar with "Открыть в Визуализации" button
    auto* headerCard = new QFrame(rightCol);
    headerCard->setObjectName(QStringLiteral("learnCard"));
    auto* headerLay = new QHBoxLayout(headerCard);
    headerLay->setContentsMargins(14, 10, 14, 10);
    headerLay->setSpacing(12);

    auto* titleWrap = new QVBoxLayout();
    titleWrap->setSpacing(2);
    guideTitleLabel_ = new QLabel(headerCard);
    QFont tf = guideTitleLabel_->font();
    tf.setPointSize(14);
    tf.setBold(true);
    guideTitleLabel_->setFont(tf);
    guideMetaLabel_ = new QLabel(headerCard);
    guideMetaLabel_->setObjectName(QStringLiteral("hint"));
    titleWrap->addWidget(guideTitleLabel_);
    titleWrap->addWidget(guideMetaLabel_);

    openVisBtn_ = new QPushButton(QStringLiteral("Открыть в Визуализации"), headerCard);
    openVisBtn_->setProperty("accent", true);
    connect(openVisBtn_, &QPushButton::clicked, this, &LearnTab::onOpenInVisualizer);

    headerLay->addLayout(titleWrap, 1);
    headerLay->addWidget(openVisBtn_);
    rightLay->addWidget(headerCard);

    // 2. 6-card complexity & property strip
    auto* metricsRow = new QHBoxLayout();
    metricsRow->setSpacing(6);
    metricsRow->addWidget(makeInfoBadgeCard(QStringLiteral("Лучший случай"), &bestValLabel_, rightCol), 1);
    metricsRow->addWidget(makeInfoBadgeCard(QStringLiteral("Средний случай"), &avgValLabel_, rightCol), 1);
    metricsRow->addWidget(makeInfoBadgeCard(QStringLiteral("Худший случай"), &worstValLabel_, rightCol), 1);
    metricsRow->addWidget(makeInfoBadgeCard(QStringLiteral("Доп. память"), &memValLabel_, rightCol), 1);
    metricsRow->addWidget(makeInfoBadgeCard(QStringLiteral("Устойчивость"), &stableValLabel_, rightCol), 1);
    metricsRow->addWidget(makeInfoBadgeCard(QStringLiteral("Адаптивность"), &adaptiveValLabel_, rightCol), 1);
    rightLay->addLayout(metricsRow);

    // 3. Two-column content: Theory & Practice (left) + Pseudocode & C++20 (right)
    auto* bodyRow = new QHBoxLayout();
    bodyRow->setSpacing(10);

    auto* theoryGroup = new QGroupBox(QStringLiteral("Принцип работы, плюсы/минусы и применение"), rightCol);
    auto* theoryGroupLay = new QVBoxLayout(theoryGroup);
    theoryGroupLay->setContentsMargins(8, 8, 6, 8);

    auto* theoryScroll = new QScrollArea(theoryGroup);
    theoryScroll->setWidgetResizable(true);
    theoryScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* theoryContainer = new QWidget(theoryScroll);
    auto* theoryLay = new QVBoxLayout(theoryContainer);
    theoryLay->setContentsMargins(4, 2, 6, 4);
    theoryLay->setSpacing(6);

    theoryBodyLabel_ = new QLabel(theoryContainer);
    theoryBodyLabel_->setWordWrap(true);
    theoryBodyLabel_->setTextFormat(Qt::RichText);
    theoryBodyLabel_->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    theoryBodyLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    theoryLay->addWidget(theoryBodyLabel_);
    theoryLay->addStretch(1);
    theoryScroll->setWidget(theoryContainer);
    theoryGroupLay->addWidget(theoryScroll);

    auto* codeGroup = new QGroupBox(QStringLiteral("Псевдокод и реализация на C++20"), rightCol);
    auto* codeLay = new QVBoxLayout(codeGroup);
    codeLay->setContentsMargins(10, 8, 10, 10);
    codeLay->setSpacing(5);

    auto* pseudoLbl = new QLabel(QStringLiteral("Псевдокод:"), codeGroup);
    pseudoLbl->setObjectName(QStringLiteral("metricTitle"));
    pseudoEdit_ = new QPlainTextEdit(codeGroup);
    pseudoEdit_->setObjectName(QStringLiteral("codeView"));
    pseudoEdit_->setReadOnly(true);
    pseudoEdit_->setLineWrapMode(QPlainTextEdit::NoWrap);

    auto* cppLbl = new QLabel(QStringLiteral("Компактный C++-сниппет:"), codeGroup);
    cppLbl->setObjectName(QStringLiteral("metricTitle"));
    cppEdit_ = new QPlainTextEdit(codeGroup);
    cppEdit_->setObjectName(QStringLiteral("codeView"));
    cppEdit_->setReadOnly(true);
    cppEdit_->setLineWrapMode(QPlainTextEdit::NoWrap);

    codeLay->addWidget(pseudoLbl);
    codeLay->addWidget(pseudoEdit_, 2);
    codeLay->addWidget(cppLbl);
    codeLay->addWidget(cppEdit_, 3);

    bodyRow->addWidget(theoryGroup, 11);
    bodyRow->addWidget(codeGroup, 10);
    rightLay->addLayout(bodyRow, 1);

    root->addWidget(rightCol, 1);
    return page;
}

QWidget* LearnTab::buildMatrixSubTab() {
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(8, 8, 8, 8);
    lay->setSpacing(8);

    auto* topBar = new QFrame(page);
    topBar->setObjectName(QStringLiteral("benchChartBar"));
    auto* barLay = new QHBoxLayout(topBar);
    barLay->setContentsMargins(10, 6, 10, 6);
    barLay->setSpacing(10);

    auto* hint = new QLabel(
        QStringLiteral("Нажмите на заголовок любого столбца для сортировки по сложности, памяти или устойчивости. "
                       "Двойной клик по строке открывает подробную карточку алгоритма."),
        topBar);
    hint->setObjectName(QStringLiteral("hint"));
    hint->setWordWrap(true);

    matrixGuideBtn_ = new QPushButton(QStringLiteral("Карточка в справочнике"), topBar);
    matrixVisBtn_ = new QPushButton(QStringLiteral("Открыть в Визуализации"), topBar);
    matrixVisBtn_->setProperty("accent", true);

    connect(matrixGuideBtn_, &QPushButton::clicked, this, &LearnTab::onMatrixOpenGuide);
    connect(matrixVisBtn_, &QPushButton::clicked, this, &LearnTab::onMatrixOpenVisualizer);

    barLay->addWidget(hint, 1);
    barLay->addWidget(matrixGuideBtn_);
    barLay->addWidget(matrixVisBtn_);
    lay->addWidget(topBar);

    matrixTable_ = new QTableWidget(0, 9, page);
    matrixTable_->setHorizontalHeaderLabels({
        QStringLiteral("Алгоритм"),
        QStringLiteral("Категория"),
        QStringLiteral("Лучший"),
        QStringLiteral("Средний"),
        QStringLiteral("Худший"),
        QStringLiteral("Память"),
        QStringLiteral("Устойчив"),
        QStringLiteral("Адаптивен"),
        QStringLiteral("Тип / метод"),
    });
    matrixTable_->setAlternatingRowColors(true);
    matrixTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    matrixTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    matrixTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    matrixTable_->setSortingEnabled(true);
    matrixTable_->verticalHeader()->setVisible(false);
    matrixTable_->verticalHeader()->setDefaultSectionSize(28);

    auto* hh = matrixTable_->horizontalHeader();
    hh->setHighlightSections(false);
    hh->setStretchLastSection(false);
    hh->setMinimumSectionSize(60);
    hh->setSectionResizeMode(QHeaderView::Interactive);
    hh->setSectionResizeMode(0, QHeaderView::Stretch);

    QFont headerFont = matrixTable_->font();
    headerFont.setBold(true);
    const QFontMetrics fm(headerFont);
    const std::array<int, 9> minWidths = {0, 128, 96, 102, 102, 90, 84, 90, 188};
    for (int col = 1; col < 9; ++col) {
        const QString title = matrixTable_->horizontalHeaderItem(col)->text();
        matrixTable_->setColumnWidth(
            col, std::max(minWidths[static_cast<std::size_t>(col)], fm.horizontalAdvance(title) + 32));
    }

    connect(matrixTable_, &QTableWidget::itemSelectionChanged, this, [this] {
        const int row = matrixTable_->currentRow();
        if (row < 0) return;
        const auto* item = matrixTable_->item(row, 0);
        if (item == nullptr) return;
        const std::string id = item->data(Qt::UserRole + 1).toString().toStdString();
        const auto* algo = sortlab::AlgorithmRegistry::findById(id);
        matrixVisBtn_->setEnabled(algo != nullptr && !algo->isBaseline());
    });
    connect(matrixTable_, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        const auto* item = matrixTable_->item(row, 0);
        if (item == nullptr) return;
        selectAlgorithmInGuide(item->data(Qt::UserRole + 1).toString());
        subTabs_->setCurrentIndex(0);
    });

    lay->addWidget(matrixTable_, 1);
    return page;
}

QWidget* LearnTab::buildQuizSubTab() {
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(8, 8, 8, 8);
    lay->setSpacing(8);

    // 1. Top score & progress bar
    auto* topBar = new QFrame(page);
    topBar->setObjectName(QStringLiteral("benchToolbar"));
    auto* topLay = new QHBoxLayout(topBar);
    topLay->setContentsMargins(12, 8, 12, 8);
    topLay->setSpacing(12);

    quizProgressLabel_ = new QLabel(QStringLiteral("Вопрос 1 из 12"), topBar);
    QFont pf = quizProgressLabel_->font();
    pf.setBold(true);
    quizProgressLabel_->setFont(pf);

    quizProgressBar_ = new QProgressBar(topBar);
    quizProgressBar_->setObjectName(QStringLiteral("benchProgress"));
    quizProgressBar_->setRange(0, std::max(1, static_cast<int>(questions_.size())));
    quizProgressBar_->setValue(0);
    quizProgressBar_->setFormat(QStringLiteral("Отвечено: %v / %m"));

    quizScoreLabel_ = new QLabel(QStringLiteral("Верных ответов: 0 / 0"), topBar);
    quizScoreLabel_->setFont(pf);

    quizRestartBtn_ = new QPushButton(QStringLiteral("Начать заново"), topBar);
    connect(quizRestartBtn_, &QPushButton::clicked, this, &LearnTab::onQuizRestart);

    topLay->addWidget(quizProgressLabel_);
    topLay->addWidget(quizProgressBar_, 1);
    topLay->addWidget(quizScoreLabel_);
    topLay->addWidget(quizRestartBtn_);
    lay->addWidget(topBar);

    // 2. Question quick-jump pills (1..N)
    quizDotsBar_ = new QWidget(page);
    auto* dotsLay = new QHBoxLayout(quizDotsBar_);
    dotsLay->setContentsMargins(2, 0, 2, 0);
    dotsLay->setSpacing(5);
    auto* navHint = new QLabel(QStringLiteral("Вопросы:"), quizDotsBar_);
    navHint->setObjectName(QStringLiteral("metricTitle"));
    dotsLay->addWidget(navHint);
    dotsLay->addStretch(1);
    lay->addWidget(quizDotsBar_);

    // 3. Main Question Card
    auto* qCard = new QFrame(page);
    qCard->setObjectName(QStringLiteral("learnCard"));
    auto* qLay = new QVBoxLayout(qCard);
    qLay->setContentsMargins(18, 14, 18, 14);
    qLay->setSpacing(10);

    quizTopicLabel_ = new QLabel(qCard);
    quizTopicLabel_->setObjectName(QStringLiteral("metricTitle"));
    qLay->addWidget(quizTopicLabel_);

    quizQuestionLabel_ = new QLabel(qCard);
    quizQuestionLabel_->setWordWrap(true);
    QFont qf = quizQuestionLabel_->font();
    qf.setPointSize(12);
    qf.setBold(true);
    quizQuestionLabel_->setFont(qf);
    qLay->addWidget(quizQuestionLabel_);

    qLay->addSpacing(2);
    for (int i = 0; i < 4; ++i) {
        auto* btn = new QPushButton(qCard);
        btn->setObjectName(QStringLiteral("quizOptionBtn"));
        btn->setCursor(Qt::PointingHandCursor);
        connect(btn, &QPushButton::clicked, this, [this, i] { onQuizOptionClicked(i); });
        quizOptionBtns_[static_cast<std::size_t>(i)] = btn;
        qLay->addWidget(btn);
    }

    // Instant explanation box
    quizExplainFrame_ = new QFrame(qCard);
    quizExplainFrame_->setObjectName(QStringLiteral("quizExplain"));
    auto* exLay = new QVBoxLayout(quizExplainFrame_);
    exLay->setContentsMargins(12, 9, 12, 9);
    exLay->setSpacing(3);

    quizExplainTitle_ = new QLabel(quizExplainFrame_);
    QFont ef = quizExplainTitle_->font();
    ef.setBold(true);
    quizExplainTitle_->setFont(ef);
    quizExplainBody_ = new QLabel(quizExplainFrame_);
    quizExplainBody_->setWordWrap(true);

    exLay->addWidget(quizExplainTitle_);
    exLay->addWidget(quizExplainBody_);
    quizExplainFrame_->hide();
    qLay->addWidget(quizExplainFrame_);

    qLay->addStretch(1);

    // Bottom navigation buttons
    auto* navRow = new QHBoxLayout();
    navRow->setSpacing(8);
    quizPrevBtn_ = new QPushButton(QStringLiteral("← Предыдущий"), qCard);
    quizCheckBtn_ = new QPushButton(QStringLiteral("Проверить ответ"), qCard);
    quizCheckBtn_->setProperty("accent", true);
    quizNextBtn_ = new QPushButton(QStringLiteral("Следующий вопрос →"), qCard);

    connect(quizPrevBtn_, &QPushButton::clicked, this, &LearnTab::onQuizPrev);
    connect(quizCheckBtn_, &QPushButton::clicked, this, &LearnTab::onQuizCheckAnswer);
    connect(quizNextBtn_, &QPushButton::clicked, this, &LearnTab::onQuizNext);

    navRow->addWidget(quizPrevBtn_);
    navRow->addStretch(1);
    navRow->addWidget(quizCheckBtn_);
    navRow->addWidget(quizNextBtn_);
    qLay->addLayout(navRow);

    lay->addWidget(qCard, 1);
    return page;
}

void LearnTab::rebuildGuideList() {
    const QString filter = searchEdit_->text().trimmed().toLower();
    const int catFilter = categoryCombo_->currentData().toInt();
    const QString prevSelected = QString::fromStdString(currentAlgoId_);

    QSignalBlocker blocker(algoList_);
    algoList_->clear();

    int rowToSelect = 0;
    for (sortlab::ISortAlgorithm* algo : sortlab::AlgorithmRegistry::all()) {
        if (catFilter >= 0 && static_cast<int>(algo->category()) != catFilter) {
            continue;
        }
        const QString fullName = qs(algo->name());
        const QString idStr = qs(algo->id());
        if (!filter.isEmpty() && !fullName.toLower().contains(filter) &&
            !idStr.toLower().contains(filter)) {
            continue;
        }

        auto* item = new QListWidgetItem(shortNavName(algo), algoList_);
        item->setData(Qt::UserRole, idStr);
        item->setToolTip(QStringLiteral("%1 (%2) — %3")
                             .arg(fullName, idStr, categoryNameRu(algo->category())));
        if (idStr == prevSelected) {
            rowToSelect = algoList_->count() - 1;
        }
    }

    if (algoList_->count() > 0) {
        algoList_->setCurrentRow(rowToSelect);
        const std::string chosen =
            algoList_->item(rowToSelect)->data(Qt::UserRole).toString().toStdString();
        updateGuideDetails(chosen);
    }
}

void LearnTab::onFilterChanged() {
    rebuildGuideList();
}

void LearnTab::onGuideSelectionChanged() {
    const auto* item = algoList_->currentItem();
    if (item == nullptr) return;
    updateGuideDetails(item->data(Qt::UserRole).toString().toStdString());
}

void LearnTab::updateGuideDetails(const std::string& algoId) {
    const sortlab::ISortAlgorithm* algo = sortlab::AlgorithmRegistry::findById(algoId);
    if (algo == nullptr) return;

    currentAlgoId_ = algoId;
    const AlgoGuideData g = guideFor(algoId);
    const sortlab::ComplexityInfo cx = algo->theoreticalComplexity();

    guideTitleLabel_->setText(qs(algo->name()));
    guideMetaLabel_->setText(
        QStringLiteral("Категория: %1   •   Метод: %2   •   ID: %3")
            .arg(categoryNameRu(algo->category()), g.typeLabel, qs(algo->id())));

    if (algo->isBaseline()) {
        openVisBtn_->setEnabled(false);
        openVisBtn_->setText(QStringLiteral("Эталон STL (в Бенчмаркинге)"));
        openVisBtn_->setToolTip(
            QStringLiteral("Обёртки std::sort и std::stable_sort используются как закрытые эталоны во вкладке «Бенчмаркинг»."));
    } else {
        openVisBtn_->setEnabled(true);
        openVisBtn_->setText(QStringLiteral("Открыть в Визуализации"));
        openVisBtn_->setToolTip(
            QStringLiteral("Перейти на вкладку «Визуализация» и выбрать алгоритм «%1»")
                .arg(qs(algo->name())));
    }

    bestValLabel_->setText(qs(cx.best));
    avgValLabel_->setText(qs(cx.average));
    worstValLabel_->setText(qs(cx.worst));
    memValLabel_->setText(qs(cx.memory));

    const bool stable = algo->isStableByTheory();
    stableValLabel_->setText(stable ? QStringLiteral("Да (устойчив)") : QStringLiteral("Нет"));
    stableValLabel_->setStyleSheet(
        QStringLiteral("color: %1;").arg((stable ? palette_.sorted : palette_.textMuted).name()));

    adaptiveValLabel_->setText(g.adaptive);
    QColor adCol = palette_.textMuted;
    if (g.adaptive == QStringLiteral("Да")) adCol = palette_.sorted;
    else if (g.adaptive == QStringLiteral("Частично")) adCol = palette_.compare;
    adaptiveValLabel_->setStyleSheet(QStringLiteral("color: %1;").arg(adCol.name()));

    const QString accentHex = palette_.accent.name();
    const QString okHex = palette_.sorted.name();
    const QString errHex = palette_.swap.name();
    const QString mutedHex = palette_.textMuted.name();

    auto makeBullets = [](const QStringList& items, const QString& dotColor) {
        QString html;
        for (const QString& line : items) {
            html += QStringLiteral(
                        "<div style='margin: 2px 0 3px 0;'>"
                        "<span style='color:%1; font-weight:700;'>•</span> %2</div>")
                        .arg(dotColor, line.toHtmlEscaped());
        }
        return html;
    };

    const QString html = QStringLiteral(
        "<div style='line-height:1.42;'>"
        "<div style='color:%1; font-weight:700; font-size:11px; text-transform:uppercase; margin-bottom:2px;'>"
        "Идея работы простыми словами</div>"
        "<div style='margin-bottom:9px;'>%2</div>"
        "<div style='color:%3; font-weight:700; font-size:11px; text-transform:uppercase; margin-bottom:2px;'>"
        "Адаптивность</div>"
        "<div style='margin-bottom:9px;'>%4</div>"
        "<div style='color:%5; font-weight:700; font-size:11px; text-transform:uppercase; margin-bottom:2px;'>"
        "Преимущества</div>"
        "<div style='margin-bottom:9px;'>%6</div>"
        "<div style='color:%7; font-weight:700; font-size:11px; text-transform:uppercase; margin-bottom:2px;'>"
        "Ограничения и минусы</div>"
        "<div style='margin-bottom:9px;'>%8</div>"
        "<div style='color:%1; font-weight:700; font-size:11px; text-transform:uppercase; margin-bottom:2px;'>"
        "Когда применять на практике</div>"
        "<div>%9</div>"
        "</div>")
        .arg(accentHex,
             g.idea.toHtmlEscaped(),
             mutedHex,
             g.adaptiveNote.toHtmlEscaped(),
             okHex,
             makeBullets(g.pros, okHex),
             errHex,
             makeBullets(g.cons, errHex),
             g.whenToUse.toHtmlEscaped());

    theoryBodyLabel_->setText(html);
    pseudoEdit_->setPlainText(numberCodeLines(algo->pseudocode()));
    cppEdit_->setPlainText(qs(algo->cppSnippet()));
}

bool LearnTab::selectAlgorithmInGuide(const QString& algoId) {
    if (algoId.isEmpty()) return false;
    {
        QSignalBlocker b1(searchEdit_);
        QSignalBlocker b2(categoryCombo_);
        searchEdit_->clear();
        categoryCombo_->setCurrentIndex(0);
    }
    rebuildGuideList();
    for (int i = 0; i < algoList_->count(); ++i) {
        if (algoList_->item(i)->data(Qt::UserRole).toString() == algoId) {
            algoList_->setCurrentRow(i);
            return true;
        }
    }
    return false;
}

void LearnTab::triggerOpenInVisualizer() {
    onOpenInVisualizer();
}

void LearnTab::onOpenInVisualizer() {
    const auto* algo = sortlab::AlgorithmRegistry::findById(currentAlgoId_);
    if (algo == nullptr || algo->isBaseline()) return;
    emit openInVisualizerRequested(QString::fromStdString(currentAlgoId_));
}

void LearnTab::populateMatrixTable() {
    if (matrixTable_ == nullptr) return;
    matrixTable_->setSortingEnabled(false);
    const auto allAlgos = sortlab::AlgorithmRegistry::all();
    matrixTable_->setRowCount(static_cast<int>(allAlgos.size()));

    for (int r = 0; r < static_cast<int>(allAlgos.size()); ++r) {
        const sortlab::ISortAlgorithm* algo = allAlgos[static_cast<std::size_t>(r)];
        const std::string id(algo->id());
        const AlgoGuideData g = guideFor(id);
        const sortlab::ComplexityInfo cx = algo->theoreticalComplexity();
        const bool baseline = algo->isBaseline();
        const bool stable = algo->isStableByTheory();

        auto* nameItem = new QTableWidgetItem(qs(algo->name()));
        nameItem->setData(Qt::UserRole + 1, qs(algo->id()));
        if (baseline) {
            QFont bf = nameItem->font();
            bf.setBold(true);
            nameItem->setFont(bf);
        }

        auto* catItem = new RankedTableItem(categoryNameRu(algo->category()),
                                            static_cast<double>(algo->category()));

        auto* bestItem = new RankedTableItem(qs(cx.best), timeComplexityRank(cx.best));
        bestItem->setTextAlignment(Qt::AlignCenter);

        auto* avgItem = new RankedTableItem(qs(cx.average), timeComplexityRank(cx.average));
        avgItem->setTextAlignment(Qt::AlignCenter);

        auto* worstItem = new RankedTableItem(qs(cx.worst), timeComplexityRank(cx.worst));
        worstItem->setTextAlignment(Qt::AlignCenter);

        auto* memItem = new RankedTableItem(qs(cx.memory), memoryComplexityRank(cx.memory));
        memItem->setTextAlignment(Qt::AlignCenter);

        auto* stabItem = new RankedTableItem(stable ? QStringLiteral("Да") : QStringLiteral("Нет"),
                                             stable ? 0.0 : 1.0);
        stabItem->setTextAlignment(Qt::AlignCenter);
        stabItem->setForeground(stable ? palette_.sorted : palette_.textMuted);

        double adRank = 2.0;
        QColor adColor = palette_.textMuted;
        if (g.adaptive == QStringLiteral("Да")) {
            adRank = 0.0;
            adColor = palette_.sorted;
        } else if (g.adaptive == QStringLiteral("Частично")) {
            adRank = 1.0;
            adColor = palette_.compare;
        }
        auto* adItem = new RankedTableItem(g.adaptive, adRank);
        adItem->setTextAlignment(Qt::AlignCenter);
        adItem->setForeground(adColor);

        auto* typeItem = new QTableWidgetItem(g.typeLabel);

        matrixTable_->setItem(r, 0, nameItem);
        matrixTable_->setItem(r, 1, catItem);
        matrixTable_->setItem(r, 2, bestItem);
        matrixTable_->setItem(r, 3, avgItem);
        matrixTable_->setItem(r, 4, worstItem);
        matrixTable_->setItem(r, 5, memItem);
        matrixTable_->setItem(r, 6, stabItem);
        matrixTable_->setItem(r, 7, adItem);
        matrixTable_->setItem(r, 8, typeItem);
    }

    matrixTable_->setSortingEnabled(true);
    if (matrixTable_->rowCount() > 0 && matrixTable_->currentRow() < 0) {
        matrixTable_->selectRow(0);
    }
}

void LearnTab::onMatrixOpenGuide() {
    const int row = matrixTable_->currentRow();
    if (row < 0) return;
    const auto* item = matrixTable_->item(row, 0);
    if (item == nullptr) return;
    selectAlgorithmInGuide(item->data(Qt::UserRole + 1).toString());
    subTabs_->setCurrentIndex(0);
}

void LearnTab::onMatrixOpenVisualizer() {
    const int row = matrixTable_->currentRow();
    if (row < 0) return;
    const auto* item = matrixTable_->item(row, 0);
    if (item == nullptr) return;
    const QString id = item->data(Qt::UserRole + 1).toString();
    const auto* algo = sortlab::AlgorithmRegistry::findById(id.toStdString());
    if (algo == nullptr || algo->isBaseline()) return;
    emit openInVisualizerRequested(id);
}

void LearnTab::rebuildQuizDots() {
    if (quizDotsBar_ == nullptr) return;
    auto* lay = qobject_cast<QHBoxLayout*>(quizDotsBar_->layout());
    if (lay == nullptr) return;

    for (QPushButton* b : quizDotBtns_) {
        lay->removeWidget(b);
        delete b;
    }
    quizDotBtns_.clear();

    // Insert buttons right after the "Вопросы:" label (index 1..N, before final stretch)
    for (int i = 0; i < static_cast<int>(questions_.size()); ++i) {
        auto* dot = new QPushButton(QString::number(i + 1), quizDotsBar_);
        dot->setObjectName(QStringLiteral("quizDotBtn"));
        dot->setCursor(Qt::PointingHandCursor);
        connect(dot, &QPushButton::clicked, this, [this, i] {
            currentQuizIndex_ = i;
            refreshQuizView();
        });
        lay->insertWidget(1 + i, dot);
        quizDotBtns_.push_back(dot);
    }
}

int LearnTab::quizAnsweredCount() const noexcept {
    int count = 0;
    for (const QuizAnswerState& s : quizStates_) {
        if (s.checked) ++count;
    }
    return count;
}

int LearnTab::quizCorrectCount() const noexcept {
    int score = 0;
    for (std::size_t i = 0; i < quizStates_.size() && i < questions_.size(); ++i) {
        if (quizStates_[i].checked && quizStates_[i].selectedOption == questions_[i].correctIndex) {
            ++score;
        }
    }
    return score;
}

void LearnTab::refreshQuizView() {
    const int total = static_cast<int>(questions_.size());
    if (total == 0) return;
    currentQuizIndex_ = std::clamp(currentQuizIndex_, 0, total - 1);

    const int answered = quizAnsweredCount();
    const int correct = quizCorrectCount();

    quizProgressLabel_->setText(
        QStringLiteral("Вопрос %1 из %2").arg(currentQuizIndex_ + 1).arg(total));
    quizProgressBar_->setRange(0, total);
    quizProgressBar_->setValue(answered);
    quizProgressBar_->setProperty("finished", answered == total);
    repolish(quizProgressBar_);

    if (answered == 0) {
        quizScoreLabel_->setText(QStringLiteral("Баллы: 0 / %1").arg(total));
    } else {
        const int pct = static_cast<int>(std::round(100.0 * correct / answered));
        quizScoreLabel_->setText(
            QStringLiteral("Баллы: %1 / %2 верных (%3%)").arg(correct).arg(answered).arg(pct));
    }

    for (int i = 0; i < static_cast<int>(quizDotBtns_.size()); ++i) {
        QPushButton* dot = quizDotBtns_[static_cast<std::size_t>(i)];
        QString st;
        if (i == currentQuizIndex_) {
            st = QStringLiteral("current");
        } else if (quizStates_[static_cast<std::size_t>(i)].checked) {
            const bool ok = quizStates_[static_cast<std::size_t>(i)].selectedOption ==
                            questions_[static_cast<std::size_t>(i)].correctIndex;
            st = ok ? QStringLiteral("correct") : QStringLiteral("wrong");
        }
        dot->setProperty("state", st);
        repolish(dot);
    }

    const QuizQuestion& q = questions_[static_cast<std::size_t>(currentQuizIndex_)];
    const QuizAnswerState& st = quizStates_[static_cast<std::size_t>(currentQuizIndex_)];

    quizTopicLabel_->setText(QStringLiteral("ТЕМА: %1").arg(q.topic.toUpper()));
    quizQuestionLabel_->setText(q.question);

    static constexpr std::array<const char*, 4> kLetters = {"A", "B", "C", "D"};
    for (int i = 0; i < 4; ++i) {
        QPushButton* btn = quizOptionBtns_[static_cast<std::size_t>(i)];
        btn->setText(QStringLiteral("%1.   %2")
                         .arg(QString::fromLatin1(kLetters[static_cast<std::size_t>(i)]),
                              q.options[static_cast<std::size_t>(i)]));
        btn->setEnabled(!st.checked);

        QString optState;
        if (!st.checked) {
            if (st.selectedOption == i) optState = QStringLiteral("selected");
        } else {
            if (i == q.correctIndex) {
                optState = QStringLiteral("correct");
            } else if (st.selectedOption == i) {
                optState = QStringLiteral("wrong");
            }
        }
        btn->setProperty("state", optState);
        repolish(btn);
    }

    if (st.checked) {
        const bool isRight = (st.selectedOption == q.correctIndex);
        quizExplainFrame_->setProperty("kind", isRight ? QStringLiteral("correct")
                                                       : QStringLiteral("wrong"));
        repolish(quizExplainFrame_);

        if (isRight) {
            quizExplainTitle_->setText(QStringLiteral("Верно!"));
            quizExplainTitle_->setStyleSheet(
                QStringLiteral("color: %1;").arg(palette_.sorted.name()));
        } else {
            quizExplainTitle_->setText(
                QStringLiteral("Неверно — правильный вариант: %1")
                    .arg(QString::fromLatin1(kLetters[static_cast<std::size_t>(q.correctIndex)])));
            quizExplainTitle_->setStyleSheet(
                QStringLiteral("color: %1;").arg(palette_.swap.name()));
        }

        QString body = q.explanation;
        if (answered == total) {
            const int finalPct = static_cast<int>(std::round(100.0 * correct / total));
            body += QStringLiteral("\n\nИтог мини-теста: %1 из %2 (%3%). %4")
                        .arg(correct)
                        .arg(total)
                        .arg(finalPct)
                        .arg(finalPct >= 80
                                 ? QStringLiteral("Отличное владение теорией и практикой сортировок!")
                                 : QStringLiteral("Повторите карточки алгоритмов в справочнике и попробуйте ещё раз."));
        }
        quizExplainBody_->setText(body);
        quizExplainFrame_->show();
    } else {
        quizExplainFrame_->hide();
    }

    quizPrevBtn_->setEnabled(currentQuizIndex_ > 0);
    quizCheckBtn_->setEnabled(!st.checked && st.selectedOption >= 0);
    quizNextBtn_->setEnabled(currentQuizIndex_ + 1 < total);
}

void LearnTab::onQuizOptionClicked(int optionIndex) {
    if (questions_.empty()) return;
    QuizAnswerState& st = quizStates_[static_cast<std::size_t>(currentQuizIndex_)];
    if (st.checked) return;
    st.selectedOption = std::clamp(optionIndex, 0, 3);
    refreshQuizView();
}

void LearnTab::onQuizCheckAnswer() {
    if (questions_.empty()) return;
    QuizAnswerState& st = quizStates_[static_cast<std::size_t>(currentQuizIndex_)];
    if (st.checked || st.selectedOption < 0) return;
    st.checked = true;
    refreshQuizView();
}

void LearnTab::onQuizPrev() {
    if (currentQuizIndex_ > 0) {
        --currentQuizIndex_;
        refreshQuizView();
    }
}

void LearnTab::onQuizNext() {
    if (currentQuizIndex_ + 1 < static_cast<int>(questions_.size())) {
        ++currentQuizIndex_;
        refreshQuizView();
    }
}

void LearnTab::onQuizRestart() {
    quizStates_.assign(questions_.size(), QuizAnswerState{});
    currentQuizIndex_ = 0;
    refreshQuizView();
}

bool LearnTab::selfCheck(QString* error) {
    auto fail = [error](const QString& msg) {
        if (error != nullptr) *error = msg;
        return false;
    };

    if (!guideJsonLoaded_ || !quizJsonLoaded_) {
        return fail(QStringLiteral("LearnTab selfCheck: JSON guide or quiz failed to load"));
    }

    const auto allAlgos = sortlab::AlgorithmRegistry::all();
    if (guideById_.size() < allAlgos.size()) {
        return fail(QStringLiteral("LearnTab selfCheck: guide has %1 entries, expected %2")
                        .arg(guideById_.size())
                        .arg(allAlgos.size()));
    }
    for (const sortlab::ISortAlgorithm* algo : allAlgos) {
        const auto it = guideById_.find(std::string(algo->id()));
        if (it == guideById_.end() || it->second.idea.isEmpty() || it->second.pros.isEmpty() ||
            it->second.cons.isEmpty() || it->second.whenToUse.isEmpty()) {
            return fail(QStringLiteral("LearnTab selfCheck: incomplete guide for %1")
                            .arg(qs(algo->id())));
        }
    }

    if (matrixTable_->rowCount() != static_cast<int>(allAlgos.size())) {
        return fail(QStringLiteral("LearnTab selfCheck: matrix row count mismatch"));
    }

    if (questions_.size() < 10u) {
        return fail(QStringLiteral("LearnTab selfCheck: expected >= 10 quiz questions, got %1")
                        .arg(questions_.size()));
    }

    // Exercise quiz answering (correct + wrong) and full reset
    onQuizRestart();
    onQuizOptionClicked(questions_[0].correctIndex);
    onQuizCheckAnswer();
    if (quizAnsweredCount() != 1 || quizCorrectCount() != 1 || quizExplainFrame_->isHidden()) {
        return fail(QStringLiteral("LearnTab selfCheck: correct quiz check failed"));
    }

    onQuizNext();
    const int wrongOpt = (questions_[1].correctIndex + 1) % 4;
    onQuizOptionClicked(wrongOpt);
    onQuizCheckAnswer();
    if (quizAnsweredCount() != 2 || quizCorrectCount() != 1) {
        return fail(QStringLiteral("LearnTab selfCheck: wrong quiz check score mismatch"));
    }

    onQuizRestart();
    if (quizAnsweredCount() != 0 || quizCorrectCount() != 0 || currentQuizIndex_ != 0) {
        return fail(QStringLiteral("LearnTab selfCheck: quiz restart did not reset state"));
    }

    if (!selectAlgorithmInGuide(QStringLiteral("bubble"))) {
        return fail(QStringLiteral("LearnTab selfCheck: failed to select bubble in guide"));
    }

    // "Guess the algorithm": round init, no name leak before the answer, answer handling.
    guessNewRound(12345);
    guessSetPlaying(false);
    {
        const sortlab::ISortAlgorithm* secret = sortlab::AlgorithmRegistry::findById(guess_.secretId);
        if (secret == nullptr || guessLog_.empty() || guessLog_.cursor() != 0) {
            return fail(QStringLiteral("LearnTab selfCheck: guess round was not initialised"));
        }
        for (std::size_t a = 0; a < guess_.optionIds.size(); ++a) {
            for (std::size_t b = a + 1; b < guess_.optionIds.size(); ++b) {
                if (guess_.optionIds[a] == guess_.optionIds[b]) {
                    return fail(QStringLiteral("LearnTab selfCheck: duplicate guess options"));
                }
            }
        }
        if (guess_.optionIds[static_cast<std::size_t>(guess_.correctOption)] != guess_.secretId) {
            return fail(QStringLiteral("LearnTab selfCheck: correct guess option mismatch"));
        }
        guessShowHint();
        guessShowHint();
        const QString before = guessVisibleText();
        if (before.contains(qs(secret->name()), Qt::CaseInsensitive) ||
            before.contains(QString::fromUtf8(guessSignatureFor(guess_.secretId)).left(24))) {
            return fail(QStringLiteral("LearnTab selfCheck: algorithm name leaked before the answer"));
        }
        if (!guessRevealFrame_->isHidden()) {
            return fail(QStringLiteral("LearnTab selfCheck: guess reveal visible before the answer"));
        }

        guessAnswer((guess_.correctOption + 1) % 4);  // wrong
        if (!guess_.answered || guess_.total != 1 || guess_.correct != 0 || guess_.streak != 0 ||
            guessRevealFrame_->isHidden() ||
            !guessVisibleText().contains(qs(secret->name()), Qt::CaseInsensitive)) {
            return fail(QStringLiteral("LearnTab selfCheck: wrong guess handled incorrectly"));
        }
        guessAnswer(guess_.correctOption);  // ignored: already answered
        if (guess_.total != 1) {
            return fail(QStringLiteral("LearnTab selfCheck: repeated guess answer was counted"));
        }
    }
    guessNewRound(777);
    guessAnswer(guess_.correctOption);
    if (guess_.total != 2 || guess_.correct != 1 || guess_.streak != 1) {
        return fail(QStringLiteral("LearnTab selfCheck: correct guess handled incorrectly"));
    }
    guessNewRound();
    pauseGuess();
    if (guessTimer_.isActive() || guess_.answered) {
        return fail(QStringLiteral("LearnTab selfCheck: guess timer did not stop"));
    }
    return true;
}

void LearnTab::showPreview(const LearnPreviewOptions& opts) {
    if (!opts.algoId.isEmpty()) {
        selectAlgorithmInGuide(opts.algoId);
    } else {
        selectAlgorithmInGuide(QStringLiteral("tim"));
    }

    if (opts.subTab == 2 && questions_.size() >= 3) {
        onQuizRestart();
        // Answer Q1 (correct), Q2 (wrong), and display Q3 checked (correct) with explanation
        onQuizOptionClicked(questions_[0].correctIndex);
        onQuizCheckAnswer();
        onQuizNext();
        onQuizOptionClicked((questions_[1].correctIndex + 1) % 4);
        onQuizCheckAnswer();
        onQuizNext();
        onQuizOptionClicked(questions_[2].correctIndex);
        onQuizCheckAnswer();
    }

    if (opts.subTab == 3) {
        guessNewRound(777);
        guessSetPlaying(false);
        const std::size_t target = guessLog_.size() * 45 / 100;
        while (guessLog_.cursor() < target && guessLog_.stepForward()) {
        }
        if (!opts.algoId.isEmpty()) {
            guessShowHint();
            guessAnswer((guess_.correctOption + 1) % 4);
        }
        guessRefresh();
    }

    subTabs_->setCurrentIndex(std::clamp(opts.subTab, 0, subTabs_->count() - 1));
}

// ---------------------------------------------------------------------------------------------
// Sub-tab 3: "Угадай алгоритм" (Guess the algorithm)
// ---------------------------------------------------------------------------------------------

QWidget* LearnTab::buildGuessSubTab() {
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(8, 8, 8, 8);
    lay->setSpacing(8);

    // Score bar
    auto* topBar = new QFrame(page);
    topBar->setObjectName(QStringLiteral("benchToolbar"));
    auto* topLay = new QHBoxLayout(topBar);
    topLay->setContentsMargins(12, 8, 12, 8);
    topLay->setSpacing(16);
    QFont bold = topBar->font();
    bold.setBold(true);
    auto* title = new QLabel(QStringLiteral("Какой алгоритм сортирует массив?"), topBar);
    title->setFont(bold);
    guessScoreLabel_ = new QLabel(topBar);
    guessScoreLabel_->setFont(bold);
    guessStreakLabel_ = new QLabel(topBar);
    guessStreakLabel_->setFont(bold);
    topLay->addWidget(title, 1);
    topLay->addWidget(guessScoreLabel_);
    topLay->addWidget(guessStreakLabel_);
    lay->addWidget(topBar);

    // Anonymous animation canvas + compact controls
    auto* canvasCard = new QFrame(page);
    canvasCard->setObjectName(QStringLiteral("learnCard"));
    auto* cLay = new QVBoxLayout(canvasCard);
    cLay->setContentsMargins(10, 10, 10, 8);
    cLay->setSpacing(6);

    guessCanvas_ = new VisualCanvas(canvasCard);
    guessCanvas_->setCompactMode(true);  // compact mode: no status pill, nothing can name the algorithm
    guessCanvas_->setRenderer(guessRenderer_.get());
    guessCanvas_->setLog(&guessLog_);
    guessCanvas_->setThemePalette(palette_);
    guessCanvas_->setMinimumHeight(150);
    cLay->addWidget(guessCanvas_, 1);

    auto* ctl = new QHBoxLayout();
    ctl->setSpacing(8);
    guessPlayBtn_ = new QPushButton(QStringLiteral("Пауза"), canvasCard);
    guessReplayBtn_ = new QPushButton(QStringLiteral("Повторить анимацию"), canvasCard);
    guessSpeed_ = new QSlider(Qt::Horizontal, canvasCard);
    guessSpeed_->setRange(0, 80);
    guessSpeed_->setValue(50);
    guessSpeed_->setFixedWidth(180);
    guessSpeed_->setToolTip(QStringLiteral("Скорость анимации"));
    auto* speedLbl = new QLabel(QStringLiteral("Скорость:"), canvasCard);
    speedLbl->setObjectName(QStringLiteral("hint"));
    ctl->addWidget(guessPlayBtn_);
    ctl->addWidget(guessReplayBtn_);
    ctl->addStretch(1);
    ctl->addWidget(speedLbl);
    ctl->addWidget(guessSpeed_);
    cLay->addLayout(ctl);
    lay->addWidget(canvasCard, 1);

    connect(guessPlayBtn_, &QPushButton::clicked, this, [this] {
        if (!guess_.playing && guessLog_.atEnd()) guessLog_.rewind();
        guessSetPlaying(!guess_.playing);
    });
    connect(guessReplayBtn_, &QPushButton::clicked, this, [this] { guessRestartAnimation(); });

    // Answer panel
    auto* ansCard = new QFrame(page);
    ansCard->setObjectName(QStringLiteral("learnCard"));
    auto* aLay = new QVBoxLayout(ansCard);
    aLay->setContentsMargins(12, 10, 12, 10);
    aLay->setSpacing(6);

    guessPromptLabel_ = new QLabel(QStringLiteral("Выберите алгоритм:"), ansCard);
    guessPromptLabel_->setFont(bold);
    aLay->addWidget(guessPromptLabel_);

    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(6);
    for (int i = 0; i < 4; ++i) {
        auto* btn = new QPushButton(ansCard);
        btn->setObjectName(QStringLiteral("quizOptionBtn"));
        btn->setCursor(Qt::PointingHandCursor);
        connect(btn, &QPushButton::clicked, this, [this, i] { guessAnswer(i); });
        guessOptionBtns_[static_cast<std::size_t>(i)] = btn;
        grid->addWidget(btn, i / 2, i % 2);
    }
    aLay->addLayout(grid);

    auto* hintRow = new QHBoxLayout();
    hintRow->setSpacing(8);
    guessHintBtn_ = new QPushButton(QStringLiteral("Подсказка"), ansCard);
    guessHintLabel_ = new QLabel(ansCard);
    guessHintLabel_->setWordWrap(true);
    guessHintLabel_->setObjectName(QStringLiteral("hint"));
    hintRow->addWidget(guessHintBtn_);
    hintRow->addWidget(guessHintLabel_, 1);
    aLay->addLayout(hintRow);
    connect(guessHintBtn_, &QPushButton::clicked, this, [this] { guessShowHint(); });

    guessRevealFrame_ = new QFrame(ansCard);
    guessRevealFrame_->setObjectName(QStringLiteral("quizExplain"));
    auto* rLay = new QVBoxLayout(guessRevealFrame_);
    rLay->setContentsMargins(12, 8, 12, 8);
    rLay->setSpacing(3);
    guessRevealTitle_ = new QLabel(guessRevealFrame_);
    guessRevealTitle_->setFont(bold);
    guessRevealBody_ = new QLabel(guessRevealFrame_);
    guessRevealBody_->setWordWrap(true);
    rLay->addWidget(guessRevealTitle_);
    rLay->addWidget(guessRevealBody_);
    guessRevealFrame_->hide();
    aLay->addWidget(guessRevealFrame_);

    auto* navRow = new QHBoxLayout();
    navRow->setSpacing(8);
    navRow->addStretch(1);
    guessOpenBtn_ = new QPushButton(QStringLiteral("Открыть в Визуализации"), ansCard);
    guessNextBtn_ = new QPushButton(QStringLiteral("Следующий раунд →"), ansCard);
    guessNextBtn_->setProperty("accent", true);
    navRow->addWidget(guessOpenBtn_);
    navRow->addWidget(guessNextBtn_);
    aLay->addLayout(navRow);
    guessOpenBtn_->hide();
    guessNextBtn_->hide();
    connect(guessOpenBtn_, &QPushButton::clicked, this, [this] { guessOpenInVisualizer(); });
    connect(guessNextBtn_, &QPushButton::clicked, this, [this] { guessNewRound(); });

    lay->addWidget(ansCard);
    return page;
}

void LearnTab::guessNewRound(unsigned seed) {
    guessSetPlaying(false);

    auto* rng = QRandomGenerator::global();
    const std::size_t poolSize = kGuessPool.size();

    // Secret algorithm (avoid repeating the previous one).
    std::size_t secretIdx = rng->bounded(static_cast<quint32>(poolSize));
    if (kGuessPool[secretIdx].id == guess_.lastSecretId) {
        secretIdx = (secretIdx + 1 + rng->bounded(static_cast<quint32>(poolSize - 1))) % poolSize;
    }
    guess_.secretId = kGuessPool[secretIdx].id;
    guess_.lastSecretId = guess_.secretId;

    // 3 random distractors + shuffled option order.
    std::vector<std::string> others;
    for (const GuessSignature& s : kGuessPool) {
        if (guess_.secretId != s.id) others.emplace_back(s.id);
    }
    for (std::size_t i = others.size(); i > 1; --i) {
        std::swap(others[i - 1], others[rng->bounded(static_cast<quint32>(i))]);
    }
    std::vector<std::string> opts{guess_.secretId, others[0], others[1], others[2]};
    for (std::size_t i = opts.size(); i > 1; --i) {
        std::swap(opts[i - 1], opts[rng->bounded(static_cast<quint32>(i))]);
    }
    for (std::size_t i = 0; i < 4; ++i) {
        guess_.optionIds[i] = opts[i];
        if (opts[i] == guess_.secretId) guess_.correctOption = static_cast<int>(i);
    }

    // Random array, n = 20..30, fresh seed.
    sortlab::GeneratorConfig gen;
    gen.size = 20 + rng->bounded(11u);
    gen.minValue = 1;
    gen.maxValue = 100;
    gen.distribution = sortlab::ArrayDistribution::Random;
    gen.seed = seed != 0 ? seed : (1u + rng->bounded(1'000'000u));
    const std::vector<int> values = sortlab::ArrayGenerator::generateValues(gen);
    std::vector<sortlab::SortItem> work = sortlab::ArrayGenerator::toItems(values);
    const auto [mn, mx] = std::minmax_element(values.begin(), values.end());
    guessCanvas_->setValueRange(*mn, *mx);

    sortlab::ISortAlgorithm* algo = sortlab::AlgorithmRegistry::findById(guess_.secretId);
    guessLog_.begin(work);
    if (algo != nullptr) {
        sortlab::SortConfig cfg;
        cfg.seed = gen.seed;
        sortlab::SortMetrics metrics;
        algo->runVisual(work, cfg, guessLog_, metrics);
    }
    guessLog_.rewind();

    guess_.selected = -1;
    guess_.hintLevel = 0;
    guess_.answered = false;
    guess_.eventAccumulator = 0.0;
    guessHintLabel_->clear();
    guessRevealFrame_->hide();
    guessOpenBtn_->hide();
    guessNextBtn_->hide();

    for (int i = 0; i < 4; ++i) {
        QPushButton* btn = guessOptionBtns_[static_cast<std::size_t>(i)];
        const sortlab::ISortAlgorithm* a =
            sortlab::AlgorithmRegistry::findById(guess_.optionIds[static_cast<std::size_t>(i)]);
        btn->setText(QStringLiteral("%1.  %2").arg(i + 1).arg(a != nullptr ? qs(a->name()) : QString()));
        btn->setEnabled(true);
        btn->setProperty("state", QString());
        repolish(btn);
    }
    guessHintBtn_->setEnabled(true);
    guessRefresh();
    guessSetPlaying(true);
}

void LearnTab::guessSetPlaying(bool playing) {
    guess_.playing = playing;
    if (playing) {
        if (!guessTimer_.isActive()) guessTimer_.start();
    } else {
        guessTimer_.stop();
    }
    if (guessPlayBtn_ != nullptr) {
        guessPlayBtn_->setText(playing ? QStringLiteral("Пауза") : QStringLiteral("Старт"));
    }
}

void LearnTab::guessRestartAnimation() {
    guessLog_.rewind();
    guess_.eventAccumulator = 0.0;
    guessCanvas_->setActivity(Activity::None);
    guessCanvas_->update();
    guessSetPlaying(true);
}

void LearnTab::onGuessTick() {
    if (!guess_.playing) {
        guessTimer_.stop();
        return;
    }
    const double perSecond = 5.0 * std::pow(2.0, guessSpeed_->value() / 10.0);  // 5 .. 1280 events/s
    guess_.eventAccumulator += perSecond * guessTimer_.interval() / 1000.0;
    while (guess_.eventAccumulator >= 1.0 && !guessLog_.atEnd()) {
        guessLog_.stepForward();
        guess_.eventAccumulator -= 1.0;
    }
    if (guessLog_.atEnd()) {
        guessSetPlaying(false);
    }

    Activity act = Activity::None;
    if (const sortlab::SortEvent* e = guessLog_.lastApplied(); e != nullptr) {
        if (e->type == sortlab::SortEventType::Compare) act = Activity::Compare;
        else if (e->type == sortlab::SortEventType::Swap) act = Activity::Swap;
        else if (e->type == sortlab::SortEventType::Write) act = Activity::Write;
    }
    guessCanvas_->setActivity(act);
    guessCanvas_->update();
}

void LearnTab::guessShowHint() {
    if (guess_.answered || guess_.hintLevel >= 2) return;
    const sortlab::ISortAlgorithm* a = sortlab::AlgorithmRegistry::findById(guess_.secretId);
    if (a == nullptr) return;
    ++guess_.hintLevel;

    QStringList parts;
    parts << QStringLiteral("Устойчивость: %1")
                 .arg(a->isStableByTheory() ? QStringLiteral("устойчивый") : QStringLiteral("неустойчивый"));
    parts << QStringLiteral("доп. память: %1").arg(qs(a->theoreticalComplexity().memory));
    if (guess_.hintLevel >= 2) {
        parts << QStringLiteral("в среднем %1").arg(qs(a->theoreticalComplexity().average));
        parts << QStringLiteral("в худшем %1").arg(qs(a->theoreticalComplexity().worst));
    }
    guessHintLabel_->setText(QStringLiteral("Подсказка %1/2 — ").arg(guess_.hintLevel) + parts.join(QStringLiteral(", ")));
    guessHintBtn_->setEnabled(guess_.hintLevel < 2);
}

void LearnTab::guessAnswer(int optionIndex) {
    if (guess_.answered || optionIndex < 0 || optionIndex > 3) return;
    guess_.answered = true;
    guess_.selected = optionIndex;
    ++guess_.total;
    const bool right = optionIndex == guess_.correctOption;
    if (right) {
        ++guess_.correct;
        ++guess_.streak;
    } else {
        guess_.streak = 0;
    }

    for (int i = 0; i < 4; ++i) {
        QPushButton* btn = guessOptionBtns_[static_cast<std::size_t>(i)];
        QString st;
        if (i == guess_.correctOption) st = QStringLiteral("correct");
        else if (i == optionIndex) st = QStringLiteral("wrong");
        btn->setProperty("state", st);
        btn->setEnabled(false);
        repolish(btn);
    }
    guessHintBtn_->setEnabled(false);

    const sortlab::ISortAlgorithm* a = sortlab::AlgorithmRegistry::findById(guess_.secretId);
    const QString name = a != nullptr ? qs(a->name()) : QString();
    guessRevealTitle_->setText(right ? QStringLiteral("Верно! Это — %1").arg(name)
                                     : QStringLiteral("Неверно. Это был — %1").arg(name));
    guessRevealBody_->setText(QStringLiteral("«Почерк» на анимации: ") +
                              QString::fromUtf8(guessSignatureFor(guess_.secretId)));
    guessRevealFrame_->setProperty("kind", right ? QStringLiteral("correct") : QStringLiteral("wrong"));
    repolish(guessRevealFrame_);
    guessRevealFrame_->show();
    guessOpenBtn_->show();
    guessNextBtn_->show();
    guessRefresh();
}

void LearnTab::guessRefresh() {
    if (guessScoreLabel_ == nullptr) return;
    guessScoreLabel_->setText(QStringLiteral("Угадано: %1 / %2").arg(guess_.correct).arg(guess_.total));
    guessStreakLabel_->setText(QStringLiteral("Серия: %1").arg(guess_.streak));
    if (guessRevealFrame_ != nullptr && !guessRevealFrame_->isHidden()) {
        repolish(guessRevealFrame_);
    }
    guessCanvas_->update();
}

void LearnTab::guessOpenInVisualizer() {
    if (!guess_.answered) return;  // the name must stay hidden until the answer
    emit openInVisualizerRequested(QString::fromStdString(guess_.secretId));
}

QString LearnTab::guessVisibleText() const {
    QStringList texts;
    for (const QLabel* l : {guessPromptLabel_, guessHintLabel_, guessScoreLabel_, guessStreakLabel_}) {
        if (l != nullptr && !l->isHidden()) texts << l->text();
    }
    if (guessRevealFrame_ != nullptr && !guessRevealFrame_->isHidden()) {
        texts << guessRevealTitle_->text() << guessRevealBody_->text();
    }
    // Option buttons only ever show the 4 candidate names (never marked as the secret one).
    return texts.join(QLatin1Char('\n'));
}
