#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "RackModel.h"

// 信号の流れを上から下へ並べる画面: 入力 → プラグイン（並んでいる順）→ ＋ プラグインを追加 → 出力（アプリ用ラックでは合流）。
// メインのラックでは、出力の欄の下に、そこで合流するアプリ用ラックの名前を出す。
//
// - プラグインの行は、行のどこかを上下にドラッグして並べ替える（左端にドラッグできることを示すつまみの印を出す）
// - ON/OFF で処理させるかを切り替える。行のダブルクリックか [画面] でプラグインの画面を開く
// - ⋯ メニュー（行の右クリックでも出る）: 画面を開く、複製、プラグインを更新、別のプラグインに置き換える、削除
//
// 表示する場所いっぱいの大きさにして使う（外側でスクロールさせない）。入力の欄は上端、出力の欄は行の並びのすぐ下に置き、
// 入りきらないときはプラグインの行と「＋ プラグインを追加」の部分（listViewport）だけをスクロールさせて、出力の欄を下端に残す。
class ChainView final : public juce::Component,
                        public juce::FileDragAndDropTarget,
                        private juce::ChangeListener,
                        private juce::ScrollBar::Listener,
                        private juce::Timer
{
public:
    struct Callbacks
    {
        // エクスプローラーからドロップされた .vst3 を index の位置に入れる（行数と同じなら末尾）
        std::function<void (const juce::StringArray& files, int index)> addPluginFiles;
        std::function<void (int pluginId)> openEditor;
        std::function<void (int pluginId)> removePlugin;
        std::function<void (int pluginId)> duplicatePlugin;
        std::function<void (int pluginId)> reloadPlugin;
        std::function<void (int pluginId)> replacePlugin;
        std::function<void()> addPlugin;
    };

    ChainView (RackModel& modelToUse, Callbacks callbacksToUse);
    ~ChainView() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    // プラグインの行の部分をいちばん下（「＋ プラグインを追加」が見える位置）までスクロールする（プラグインを追加したあと）
    void scrollToEnd();
    // 入力・出力の欄のメーターのピークホールド（すべての画面に共通。表示メニューで切り替える）
    static void setPeakHoldEnabled (bool enabled);
    static bool isPeakHoldEnabled();

    // 入力・出力の欄のメーターの種類（SectionMeter::toId の名前。入力・出力の欄のすべてで共通）。
    // 種類とピークホールドはメーターの上のホイールか右クリックのメニューでも変わり、そのたびに setSectionMeterChangedCallback の関数が呼ばれる
    static void setSectionMeterKind (const juce::String& id);
    static juce::String getSectionMeterKind();
    static void setSectionMeterChangedCallback (std::function<void()> callback);

    // メーター（入力・出力の欄とプラグインの行）を 1 秒に何回更新するか（すべての画面に共通。表示メニューの「メーターの fps」）。
    // 各画面が自分のタイマーで更新するので、変えると次の回から効く
    static void setMeterFramesPerSecond (int fps);
    static int getMeterFramesPerSecond();

    // FileDragAndDropTarget（.vst3 のファイルやフォルダーを受け付ける）
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray& files, int x, int y) override;
    void fileDragMove (const juce::StringArray& files, int x, int y) override;
    void fileDragExit (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

    class PluginRow;
    class GainSection;
    class ListArea;

    // PluginRow から呼ぶ（eventInThis はこの部品の座標）
    void rowDragStarted (PluginRow& row, const juce::MouseEvent& eventInRow);
    void rowDragged (const juce::MouseEvent& eventInThis);
    void rowDragEnded();
    PluginChain& getChain() { return chain; }
    const Callbacks& getCallbacks() const { return callbacks; }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void scrollBarMoved (juce::ScrollBar*, double) override;
    void timerCallback() override; // メーターの更新（getMeterFramesPerSecond() 回/秒）
    void updateMeters();
    void syncRows();
    void paintList (juce::Graphics&);     // 行の部分（ListArea）の背景・矢印・合流の札・ドラッグの影
    void paintListOver (juce::Graphics&); // 行の部分の上に描く、入る位置の線

    // 行の部分（ListArea）の座標。上端に入力の欄からの矢印、下端に出力の欄への矢印の分の余白がある
    int listContentHeight() const;
    int addTop() const;    // 「＋ プラグインを追加」の上端
    int slotTop (int index) const; // index 番目の行の上端
    juce::Rectangle<int> rowBounds (int index) const;
    int dropLineY (int insertIndex) const;
    int insertIndexAt (int centreY) const; // この高さに置いたら何番目に入るか
    int toListY (juce::Point<int> pointInThis) const; // この部品の座標を行の部分の縦の位置にする
    bool isListScrollable() const;

    RackModel& model;
    PluginChain& chain;
    Callbacks callbacks;
    std::vector<RackModel::MergedRack> mergedRacks; // 出力の手前で合流するアプリ用ラック（「＋ プラグインを追加」の左に名前の札を並べ、出力の欄へ矢印でつなぐ）

    // 行の部分だけを縦にスクロールさせる。行の部分はスクロールバーの太さだけ表示より広い（右の余白に重ねるため）ので、
    // タッチやペンのドラッグ（JUCE の既定でスクロールになる）で横に動いたら、横の位置を 0 に戻す
    struct ListViewport final : public juce::Viewport
    {
        void visibleAreaChanged (const juce::Rectangle<int>&) override
        {
            if (getViewPositionX() != 0)
                setViewPosition (0, getViewPositionY());
        }
    };

    std::unique_ptr<GainSection> inputSection, outputSection;
    ListViewport listViewport;
    bool pendingScrollToEnd = false;      // scrollToEnd が行の更新（syncRows）より先に来たら、更新の最後にスクロールする
    std::unique_ptr<ListArea> listArea;   // プラグインの行と「＋ プラグインを追加」を載せる（高さは中身に合わせる）
    std::vector<std::unique_ptr<PluginRow>> rows; // チェーンの並びと同じ順（listArea の子）
    juce::TextButton addButton;           // listArea の子
    juce::uint32 lastRestingCheckMs = 0, lastLatencyCheckMs = 0;

    // 並べ替えのドラッグ
    PluginRow* draggingRow = nullptr;
    int dragFromIndex = -1;
    int dragOffsetY = 0;
    int dropIndex = -1; // 入る位置（0 = 先頭、行数 = 末尾）

    // ファイルのドロップ（ドラッグ中だけ 0 以上）
    int fileDropIndex = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChainView)
};
