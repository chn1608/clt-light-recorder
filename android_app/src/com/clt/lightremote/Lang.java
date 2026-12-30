package com.clt.lightremote;

/** 轻量三语文本：避免依赖 Android 资源系统，切换语言后立即刷新。 */
public final class Lang {
    public static final int ZH = 0;
    public static final int EN = 1;
    public static final int JP = 2;

    public static final String[] NAMES = { "中文", "English", "日本語" };

    public static final String[][] MENU = {
        { "阈值设置", "时间设置", "定时设置", "记录界面", "记录查看", "记录启停",
          "自动校准", "语言", "告警开关", "数据清除", "关于" },
        { "Threshold", "Time", "Schedule", "Record", "History", "Start/Stop",
          "Auto Cal", "Language", "Alarm", "Clear", "About" },
        { "しきい値", "時刻設定", "タイマー", "記録画面", "履歴", "記録開始停止",
          "自動校正", "言語", "警告", "データ消去", "情報" }
    };

    private Lang() {}

    public static String t(int l, String zh, String en, String jp) {
        if (l == EN) return en;
        if (l == JP) return jp;
        return zh;
    }

    public static String menu(int l, int i) {
        if (i < 0 || i >= MENU[0].length) i = 0;
        return MENU[l][i];
    }

    public static String screen(int l, int s) {
        switch (s) {
            case 0: return t(l, "主页", "Home", "ホーム");
            case 1: return t(l, "菜单", "Menu", "メニュー");
            case 2: return t(l, "阈值设置", "Threshold", "しきい値");
            case 3: return t(l, "时间设置", "Time", "時刻設定");
            case 4: return t(l, "定时设置", "Schedule", "タイマー");
            case 5: return t(l, "记录查看", "History", "履歴");
            case 6: return t(l, "记录界面", "Record", "記録画面");
            case 7: return t(l, "自动校准", "Auto Cal", "自動校正");
            case 8: return t(l, "语言", "Language", "言語");
            case 9: return t(l, "关于", "About", "情報");
            default: return "?";
        }
    }

    public static String level(int l, int v) {
        if (v == 0) return t(l, "弱", "Low", "弱");
        if (v == 2) return t(l, "强", "High", "強");
        return t(l, "中", "Mid", "中");
    }
}
