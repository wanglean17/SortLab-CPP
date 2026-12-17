#pragma once
// "Обучение" tab: Algorithm Reference Guide (with direct jump to Visualization),
// sortable 17-algorithm Comparative Matrix, and interactive 12-question Self-Check Quiz.
// Loads reference & quiz content from `data/*.json` next to SortLab.exe with fallback to `:/data/*.json`.

#include <array>
#include <string>
#include <unordered_map>
#include <vector>

#include <QString>
#include <QStringList>
#include <QWidget>

#include "Theme.h"

class QComboBox;
class QFrame;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;
class QTableWidget;
class QTabWidget;

struct LearnPreviewOptions {
    int subTab = 0;   // 0 = Guide, 1 = Matrix, 2 = Quiz
    QString algoId;   // empty = default, or e.g. "tim", "quick"
};

class LearnTab : public QWidget {
    Q_OBJECT

public:
    explicit LearnTab(QWidget* parent = nullptr);

    void setThemePalette(const ThemePalette& palette);
    bool selectAlgorithmInGuide(const QString& algoId);
    void triggerOpenInVisualizer();

    // Headless self-check for `SortLab.exe --smoke-test`.
    [[nodiscard]] bool selfCheck(QString* error);

    // Deterministic preview state for `SortLab.exe --screenshot --tab learn`.
    void showPreview(const LearnPreviewOptions& opts);

signals:
    void openInVisualizerRequested(const QString& algoId);

private slots:
    void onFilterChanged();
    void onGuideSelectionChanged();
    void onOpenInVisualizer();
    void onMatrixOpenGuide();
    void onMatrixOpenVisualizer();
    void onQuizOptionClicked(int optionIndex);
    void onQuizCheckAnswer();
    void onQuizPrev();
    void onQuizNext();
    void onQuizRestart();

private:
    struct AlgoGuideData {
        QString typeLabel;
        QString adaptive;
        QString adaptiveNote;
        QString idea;
        QStringList pros;
        QStringList cons;
        QString whenToUse;
    };

    struct QuizQuestion {
        QString topic;
        QString question;
        std::array<QString, 4> options;
        int correctIndex = 0;
        QString explanation;
    };

    struct QuizAnswerState {
        int selectedOption = -1;
        bool checked = false;
    };

    void loadExternalOrEmbeddedData();
    void buildUi();
    QWidget* buildGuideSubTab();
    QWidget* buildMatrixSubTab();
    QWidget* buildQuizSubTab();

    void rebuildGuideList();
    void updateGuideDetails(const std::string& algoId);
    void populateMatrixTable();
    void rebuildQuizDots();
    void refreshQuizView();

    [[nodiscard]] AlgoGuideData guideFor(const std::string& id) const;
    [[nodiscard]] int quizAnsweredCount() const noexcept;
    [[nodiscard]] int quizCorrectCount() const noexcept;

    ThemePalette palette_ = Theme::paletteFor(ThemeMode::Dark);
    std::unordered_map<std::string, AlgoGuideData> guideById_;
    std::vector<QuizQuestion> questions_;
    std::vector<QuizAnswerState> quizStates_;
    std::string currentAlgoId_;
    int currentQuizIndex_ = 0;
    bool guideJsonLoaded_ = false;
    bool quizJsonLoaded_ = false;

    QTabWidget* subTabs_ = nullptr;

    // Sub-tab 0: Guide
    QLineEdit* searchEdit_ = nullptr;
    QComboBox* categoryCombo_ = nullptr;
    QListWidget* algoList_ = nullptr;
    QLabel* guideTitleLabel_ = nullptr;
    QLabel* guideMetaLabel_ = nullptr;
    QPushButton* openVisBtn_ = nullptr;
    QLabel* bestValLabel_ = nullptr;
    QLabel* avgValLabel_ = nullptr;
    QLabel* worstValLabel_ = nullptr;
    QLabel* memValLabel_ = nullptr;
    QLabel* stableValLabel_ = nullptr;
    QLabel* adaptiveValLabel_ = nullptr;
    QLabel* theoryBodyLabel_ = nullptr;
    QPlainTextEdit* pseudoEdit_ = nullptr;
    QPlainTextEdit* cppEdit_ = nullptr;

    // Sub-tab 1: Comparative Matrix
    QTableWidget* matrixTable_ = nullptr;
    QPushButton* matrixGuideBtn_ = nullptr;
    QPushButton* matrixVisBtn_ = nullptr;

    // Sub-tab 2: Quiz
    QLabel* quizProgressLabel_ = nullptr;
    QProgressBar* quizProgressBar_ = nullptr;
    QLabel* quizScoreLabel_ = nullptr;
    QPushButton* quizRestartBtn_ = nullptr;
    QWidget* quizDotsBar_ = nullptr;
    std::vector<QPushButton*> quizDotBtns_;
    QLabel* quizTopicLabel_ = nullptr;
    QLabel* quizQuestionLabel_ = nullptr;
    std::array<QPushButton*, 4> quizOptionBtns_{};
    QFrame* quizExplainFrame_ = nullptr;
    QLabel* quizExplainTitle_ = nullptr;
    QLabel* quizExplainBody_ = nullptr;
    QPushButton* quizPrevBtn_ = nullptr;
    QPushButton* quizCheckBtn_ = nullptr;
    QPushButton* quizNextBtn_ = nullptr;
};
