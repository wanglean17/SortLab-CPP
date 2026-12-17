#pragma once
// "Обучение" tab: Algorithm Reference Guide (with direct jump to Visualization),
// sortable 17-algorithm Comparative Matrix, and interactive 12-question Self-Check Quiz.
// Loads reference & quiz content from `data/*.json` next to SortLab.exe with fallback to `:/data/*.json`.

#include <array>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <QString>
#include <QStringList>
#include <QTimer>
#include <QWidget>

#include "Theme.h"
#include "core/EventLog.h"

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
class QSlider;
class VisualCanvas;
class BarRenderer;

struct LearnPreviewOptions {
    int subTab = 0;   // 0 = Guide, 1 = Matrix, 2 = Quiz, 3 = Guess the algorithm
    QString algoId;   // empty = default, or e.g. "tim", "quick" (subTab 3: reveal after a wrong answer)
};

class LearnTab : public QWidget {
    Q_OBJECT

public:
    explicit LearnTab(QWidget* parent = nullptr);
    ~LearnTab() override;

    void setThemePalette(const ThemePalette& palette);
    bool selectAlgorithmInGuide(const QString& algoId);
    void triggerOpenInVisualizer();
    void pauseGuess();  // stops the "Guess the algorithm" animation timer

    // Headless self-check for `SortLab.exe --smoke-test`.
    [[nodiscard]] bool selfCheck(QString* error);

    // Deterministic preview state for `SortLab.exe --screenshot --tab learn`.
    void showPreview(const LearnPreviewOptions& opts);

protected:
    void hideEvent(QHideEvent* event) override;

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
    void onGuessTick();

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
    QWidget* buildGuessSubTab();

    // "Guess the algorithm" game
    void guessNewRound(unsigned seed = 0);
    void guessSetPlaying(bool playing);
    void guessRestartAnimation();
    void guessAnswer(int optionIndex);
    void guessShowHint();
    void guessRefresh();
    void guessOpenInVisualizer();
    [[nodiscard]] QString guessVisibleText() const;  // all text visible in the game page (for leak check)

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

    struct GuessState {
        std::string secretId;
        std::string lastSecretId;
        std::array<std::string, 4> optionIds;
        int correctOption = 0;
        int selected = -1;
        int hintLevel = 0;
        int total = 0;
        int correct = 0;
        int streak = 0;
        bool answered = false;
        bool playing = false;
        double eventAccumulator = 0.0;
    } guess_;
    sortlab::EventLog guessLog_;
    std::unique_ptr<BarRenderer> guessRenderer_;
    QTimer guessTimer_;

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

    // Sub-tab 3: Guess the algorithm
    VisualCanvas* guessCanvas_ = nullptr;
    QPushButton* guessPlayBtn_ = nullptr;
    QPushButton* guessReplayBtn_ = nullptr;
    QSlider* guessSpeed_ = nullptr;
    QLabel* guessScoreLabel_ = nullptr;
    QLabel* guessStreakLabel_ = nullptr;
    QLabel* guessPromptLabel_ = nullptr;
    std::array<QPushButton*, 4> guessOptionBtns_{};
    QPushButton* guessHintBtn_ = nullptr;
    QLabel* guessHintLabel_ = nullptr;
    QFrame* guessRevealFrame_ = nullptr;
    QLabel* guessRevealTitle_ = nullptr;
    QLabel* guessRevealBody_ = nullptr;
    QPushButton* guessNextBtn_ = nullptr;
    QPushButton* guessOpenBtn_ = nullptr;
};
