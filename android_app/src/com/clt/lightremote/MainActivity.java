package com.clt.lightremote;

import android.app.Activity;
import android.app.AlertDialog;
import android.app.DatePickerDialog;
import android.app.TimePickerDialog;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothGatt;
import android.bluetooth.BluetoothGattCallback;
import android.bluetooth.BluetoothGattCharacteristic;
import android.bluetooth.BluetoothGattDescriptor;
import android.bluetooth.BluetoothGattService;
import android.bluetooth.BluetoothManager;
import android.bluetooth.BluetoothProfile;
import android.bluetooth.BluetoothStatusCodes;
import android.bluetooth.le.BluetoothLeScanner;
import android.bluetooth.le.ScanCallback;
import android.bluetooth.le.ScanRecord;
import android.bluetooth.le.ScanResult;
import android.content.ContentValues;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.graphics.Bitmap;
import android.graphics.Color;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.os.Handler;
import android.os.Looper;
import android.os.ParcelUuid;
import android.provider.MediaStore;
import android.util.Log;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.Spinner;
import android.widget.Switch;
import android.widget.TextView;
import android.widget.Toast;

import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.text.SimpleDateFormat;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Calendar;
import java.util.Date;
import java.util.List;
import java.util.Locale;
import java.util.UUID;

/** 原生可视化遥控器：所有功能用按钮/开关/时间选择器完成，不再发送按键序列。 */
public class MainActivity extends Activity {
    private static final UUID SERVICE = UUID.fromString("9ECADC24-0EE5-A9E0-93F3-A3B50100406E");
    private static final UUID CCCD = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb");
    private static final UUID UUID_TX = UUID.fromString("9ECADC24-0EE5-A9E0-93F3-A3B50300406E");
    private static final UUID UUID_RX = UUID.fromString("9ECADC24-0EE5-A9E0-93F3-A3B50200406E");

    private int lang = Lang.ZH;
    private boolean suppressLang = false;
    private boolean suppressSwitch = false;

    private TextView title, status, live, recordInfo, timeInfo, schedInfo, calibInfo, historyInfo;
    private TextView recordSection, thresholdSection, timeSection, schedSection, alarmSection;
    private TextView calibSection, historySection, aboutSection, aboutInfo;
    private TextView t1Value, t2Value;
    private Button connectBtn, saveBtn, startStopBtn, applyThrBtn, setTimeBtn;
    private Button onTimeBtn, offTimeBtn, calibBtn, refreshHistBtn, clearBtn;
    private SeekBar t1Bar, t2Bar;
    private Switch alarmSwitch, schedSwitch;
    private Spinner langSpinner;
    private GraphView graph;

    private BluetoothAdapter adapter;
    private BluetoothLeScanner scanner;
    private BluetoothGatt gatt;
    private BluetoothGattCharacteristic txChar, rxChar;
    private boolean txIndicate = false;
    private boolean scanning = false;
    private boolean connected = false;
    private boolean ready = false;
    private boolean writing = false;
    private int rxWriteType = BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT;
    private final Runnable writeTimeout = () -> {
        if (writing) {
            writing = false;
            drainWrite();
        }
    };
    private final ArrayDeque<String> writeQueue = new ArrayDeque<>();
    private final StringBuilder rxBuffer = new StringBuilder();
    private final Handler handler = new Handler(Looper.getMainLooper());

    private int t1 = 800, t2 = 2500, light = 0, level = 1;
    private int rec = 0, sched = 0, alarm = 0, timeValid = 0;
    private int month = 0, day = 0, hour = 0, minute = 0, second = 0;
    private int histCount = 0, calPhase = 0;
    private long elapsed = 0, d0 = 0, d1 = 0, d2 = 0;
    private int onH = 8, onM = 0, onS = 0, offH = 18, offM = 0, offS = 0;
    private int t1Set = 800, t2Set = 2500;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        buildUi();
        BluetoothManager bm = (BluetoothManager) getSystemService(BLUETOOTH_SERVICE);
        adapter = bm == null ? null : bm.getAdapter();
        ensurePermissions();
    }

    private int dp(int v) {
        return Math.round(getResources().getDisplayMetrics().density * v);
    }

    private TextView tv(String s, int size, int color) {
        TextView t = new TextView(this);
        t.setText(s);
        t.setTextSize(size);
        t.setTextColor(color);
        t.setPadding(0, dp(4), 0, dp(4));
        return t;
    }

    private TextView section(String s) {
        TextView t = tv(s, 15, Color.rgb(103, 232, 249));
        t.setPadding(0, dp(14), 0, dp(4));
        t.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
        return t;
    }

    private Button btn(String s) {
        Button b = new Button(this);
        b.setText(s);
        b.setAllCaps(false);
        b.setTextColor(Color.rgb(229, 238, 252));
        b.setBackgroundColor(Color.rgb(27, 39, 66));
        b.setPadding(dp(8), dp(4), dp(8), dp(4));
        return b;
    }

    private void add(LinearLayout parent, View v) {
        parent.addView(v, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
    }

    private void buildUi() {
        suppressLang = true;
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(dp(14), dp(14), dp(14), dp(14));
        root.setBackgroundColor(Color.rgb(11, 16, 32));

        title = tv("", 20, Color.rgb(229, 238, 252));
        title.setGravity(Gravity.CENTER_HORIZONTAL);
        add(root, title);
        status = tv("", 12, Color.rgb(145, 163, 192));
        add(root, status);

        LinearLayout toolbar = new LinearLayout(this);
        toolbar.setOrientation(LinearLayout.HORIZONTAL);
        toolbar.setGravity(Gravity.CENTER_VERTICAL);
        connectBtn = btn("");
        connectBtn.setOnClickListener(v -> { if (connected) disconnect(); else startScan(); });
        toolbar.addView(connectBtn, new LinearLayout.LayoutParams(0, dp(46), 1.1f));
        saveBtn = btn("");
        saveBtn.setOnClickListener(v -> saveImage());
        toolbar.addView(saveBtn, new LinearLayout.LayoutParams(0, dp(46), 1f));
        langSpinner = new Spinner(this);
        ArrayAdapter<String> la = new ArrayAdapter<>(this,
                android.R.layout.simple_spinner_item, Lang.NAMES);
        la.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        langSpinner.setAdapter(la);
        langSpinner.setBackgroundColor(Color.rgb(27, 39, 66));
        langSpinner.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener() {
            @Override public void onItemSelected(android.widget.AdapterView<?> p, View v, int pos, long id) {
                if (suppressLang) return;
                lang = pos;
                if (connected) send("L," + pos);
                updateTexts();
            }
            @Override public void onNothingSelected(android.widget.AdapterView<?> p) {}
        });
        toolbar.addView(langSpinner, new LinearLayout.LayoutParams(dp(105), dp(46)));
        add(root, toolbar);

        live = tv("", 13, Color.rgb(191, 219, 254));
        add(root, live);

        graph = new GraphView(this);
        graph.setHeader("LightRecorder BLE");
        root.addView(graph, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, dp(380)));

        recordSection = section("");
        add(root, recordSection);
        startStopBtn = btn("");
        startStopBtn.setOnClickListener(v -> send(rec == 1 ? "R,0" : "R,1"));
        add(root, startStopBtn);
        recordInfo = tv("", 12, Color.rgb(145, 163, 192));
        recordInfo.setTypeface(android.graphics.Typeface.MONOSPACE);
        add(root, recordInfo);

        thresholdSection = section("");
        add(root, thresholdSection);
        t1Value = tv("", 12, Color.rgb(251, 191, 36));
        t2Value = tv("", 12, Color.rgb(245, 158, 11));
        t1Bar = new SeekBar(this);
        t1Bar.setMax(4095);
        t2Bar = new SeekBar(this);
        t2Bar.setMax(4095);
        add(root, t1Value);
        add(root, t1Bar);
        add(root, t2Value);
        add(root, t2Bar);
        t1Bar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override public void onProgressChanged(SeekBar s, int p, boolean u) {
                t1Set = p;
                t1Value.setText("T1 = " + p);
            }
            @Override public void onStartTrackingTouch(SeekBar s) {}
            @Override public void onStopTrackingTouch(SeekBar s) {}
        });
        t2Bar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override public void onProgressChanged(SeekBar s, int p, boolean u) {
                t2Set = p;
                t2Value.setText("T2 = " + p);
            }
            @Override public void onStartTrackingTouch(SeekBar s) {}
            @Override public void onStopTrackingTouch(SeekBar s) {}
        });
        applyThrBtn = btn("");
        applyThrBtn.setOnClickListener(v -> {
            int a = Math.max(50, Math.min(4000, t1Set));
            int b = Math.max(a + 100, Math.min(4095, t2Set));
            if (b <= a + 100) {
                toast(Lang.t(lang, "T2 必须至少比 T1 大 100",
                        "T2 must be at least T1+100", "T2はT1+100以上必要"));
                return;
            }
            send("T," + a + "," + b);
        });
        add(root, applyThrBtn);

        timeSection = section("");
        add(root, timeSection);
        timeInfo = tv("", 13, Color.rgb(191, 219, 254));
        timeInfo.setTypeface(android.graphics.Typeface.MONOSPACE);
        add(root, timeInfo);
        setTimeBtn = btn("");
        setTimeBtn.setOnClickListener(v -> pickDateTime());
        add(root, setTimeBtn);

        schedSection = section("");
        add(root, schedSection);
        schedSwitch = new Switch(this);
        schedSwitch.setTextColor(Color.rgb(229, 238, 252));
        schedSwitch.setOnCheckedChangeListener((buttonView, isChecked) -> {
            if (suppressSwitch) return;
            sendSchedule();
        });
        add(root, schedSwitch);
        onTimeBtn = btn("");
        onTimeBtn.setOnClickListener(v -> pickScheduleTime(true));
        add(root, onTimeBtn);
        offTimeBtn = btn("");
        offTimeBtn.setOnClickListener(v -> pickScheduleTime(false));
        add(root, offTimeBtn);
        schedInfo = tv("", 12, Color.rgb(145, 163, 192));
        schedInfo.setTypeface(android.graphics.Typeface.MONOSPACE);
        add(root, schedInfo);

        alarmSection = section("");
        add(root, alarmSection);
        alarmSwitch = new Switch(this);
        alarmSwitch.setTextColor(Color.rgb(229, 238, 252));
        alarmSwitch.setOnCheckedChangeListener((buttonView, isChecked) -> {
            if (suppressSwitch) return;
            send("A," + (isChecked ? "1" : "0"));
        });
        add(root, alarmSwitch);

        calibSection = section("");
        add(root, calibSection);
        calibInfo = tv("", 12, Color.rgb(191, 219, 254));
        add(root, calibInfo);
        calibBtn = btn("");
        calibBtn.setOnClickListener(v -> {
            if (calPhase == 1 || calPhase == 3) send("CAL,0");
            else if (calPhase == 2) send("CAL,2");
            else send("CAL,1");
        });
        add(root, calibBtn);

        historySection = section("");
        add(root, historySection);
        refreshHistBtn = btn("");
        refreshHistBtn.setOnClickListener(v -> {
            historyInfo.setText(Lang.t(lang, "加载历史…", "Loading history...", "履歴を読み込み…"));
            send("H");
        });
        add(root, refreshHistBtn);
        historyInfo = tv("", 12, Color.rgb(191, 219, 254));
        historyInfo.setTypeface(android.graphics.Typeface.MONOSPACE);
        add(root, historyInfo);
        clearBtn = btn("");
        clearBtn.setOnClickListener(v -> confirmClear());
        add(root, clearBtn);

        aboutSection = section("");
        add(root, aboutSection);
        aboutInfo = tv("", 12, Color.rgb(145, 163, 192));
        add(root, aboutInfo);

        ScrollView sv = new ScrollView(this);
        sv.setBackgroundColor(Color.rgb(11, 16, 32));
        sv.addView(root);
        setContentView(sv);

        updateTexts();
        updateState();
        suppressLang = false;
    }

    private void updateTexts() {
        title.setText(Lang.t(lang,
                "智能光照记录仪 · 蓝牙遥控",
                "LightRecorder · BLE Remote",
                "照度記録計 · BLEリモコン"));
        connectBtn.setText(connected ? Lang.t(lang, "断开", "Disconnect", "切断")
                : Lang.t(lang, "连接 BLE", "Connect BLE", "BLE接続"));
        saveBtn.setText(Lang.t(lang, "保存图像", "Save image", "画像保存"));
        recordSection.setText(Lang.t(lang, "记录", "Recording", "記録"));
        thresholdSection.setText(Lang.t(lang, "阈值", "Thresholds", "しきい値"));
        timeSection.setText(Lang.t(lang, "时间", "Time", "時刻"));
        schedSection.setText(Lang.t(lang, "定时启停", "Schedule", "タイマー"));
        alarmSection.setText(Lang.t(lang, "强光告警", "Strong-light alarm", "強光警告"));
        calibSection.setText(Lang.t(lang, "自动校准", "Auto calibration", "自動校正"));
        historySection.setText(Lang.t(lang, "历史记录", "History", "履歴"));
        aboutSection.setText(Lang.t(lang, "关于", "About", "情報"));

        startStopBtn.setText(rec == 1 ? Lang.t(lang, "停止并保存", "Stop & save", "停止して保存")
                : Lang.t(lang, "开始记录", "Start recording", "記録開始"));
        applyThrBtn.setText(Lang.t(lang, "应用阈值", "Apply thresholds", "しきい値を適用"));
        setTimeBtn.setText(Lang.t(lang, "设置日期/时间", "Set date/time", "日時を設定"));
        onTimeBtn.setText(Lang.t(lang, "开启时间：", "ON time: ", "開始時刻：")
                + String.format(Locale.US, "%02d:%02d:%02d", onH, onM, onS));
        offTimeBtn.setText(Lang.t(lang, "关闭时间：", "OFF time: ", "終了時刻：")
                + String.format(Locale.US, "%02d:%02d:%02d", offH, offM, offS));
        schedSwitch.setText(Lang.t(lang, "启用每日定时", "Enable daily schedule", "毎日のタイマー"));
        alarmSwitch.setText(Lang.t(lang, "强光时蜂鸣告警", "Buzzer on strong light", "強光時にブザー"));
        refreshHistBtn.setText(Lang.t(lang, "刷新历史", "Refresh history", "履歴を更新"));
        clearBtn.setText(Lang.t(lang, "清除全部记录", "Clear all records", "全記録を消去"));
        aboutInfo.setText(Lang.t(lang,
                "LightRecorder 实验版 · Android 15\n"
                        + "STM32F103C8T6 + ATK-BLE02\n"
                        + "图像保存到 Pictures/LightRecorder，文件名使用系统时间。",
                "LightRecorder experimental · Android 15\n"
                        + "STM32F103C8T6 + ATK-BLE02\n"
                        + "Images saved to Pictures/LightRecorder with system time.",
                "LightRecorder 実験版 · Android 15\n"
                        + "STM32F103C8T6 + ATK-BLE02\n"
                        + "画像はPictures/LightRecorderへシステム時刻で保存。"));
        t1Value.setText("T1 = " + t1Set);
        t2Value.setText("T2 = " + t2Set);
        if (!suppressLang) {
            suppressLang = true;
            langSpinner.setSelection(lang);
            suppressLang = false;
        }
        if (historyInfo != null && historyInfo.length() == 0) {
            historyInfo.setText(Lang.t(lang, "共 ", "Total ", "合計 ") + histCount
                    + Lang.t(lang, " 条记录；点“刷新历史”读取明细。", " records. Tap refresh to load.",
                                " 件。更新で明細を読み込み。"));
        }
        updateState();
    }

    private void setStatus(String s, boolean ok) {
        status.setText(s);
        status.setTextColor(ok ? Color.rgb(74, 222, 128) : Color.rgb(145, 163, 192));
    }

    private void updateState() {
        if (live == null) return;
        String lv = Lang.level(lang, level);
        live.setText(Lang.t(lang, "光照：", "Light: ", "照度：") + light + "  [" + lv + "]"
                + "    T1=" + t1 + "  T2=" + t2
                + "    " + Lang.t(lang, "记录：", "REC: ", "記録：")
                + (rec == 1 ? Lang.t(lang, "进行中", "ON", "実行中")
                            : Lang.t(lang, "空闲", "IDLE", "待機")));

        recordInfo.setText(Lang.t(lang, "本次：", "Elapsed: ", "今回：") + hms(elapsed)
                + "\n" + Lang.t(lang, "弱 / 中 / 强：", "W / M / S: ", "弱 / 中 / 強：")
                + hms(d0) + "  /  " + hms(d1) + "  /  " + hms(d2));

        if (timeValid == 1) {
            timeInfo.setText(String.format(Locale.US, "%04d-%02d-%02d  %02d:%02d:%02d",
                    Calendar.getInstance().get(Calendar.YEAR), month, day, hour, minute, second));
        } else {
            timeInfo.setText(Lang.t(lang, "时间未设置", "Time not set", "時刻未設定"));
        }

        schedInfo.setText(Lang.t(lang, "开：", "ON: ", "開始：")
                + String.format(Locale.US, "%02d:%02d:%02d", onH, onM, onS)
                + "    " + Lang.t(lang, "关：", "OFF: ", "終了：")
                + String.format(Locale.US, "%02d:%02d:%02d", offH, offM, offS)
                + "    " + (sched == 1 ? "ON" : "OFF"));

        suppressSwitch = true;
        schedSwitch.setChecked(sched == 1);
        alarmSwitch.setChecked(alarm == 1);
        suppressSwitch = false;

        if (calPhase == 1) {
            calibInfo.setText(Lang.t(lang, "弱光平均中：请遮住传感器（10 秒）",
                    "Averaging low light: cover the sensor (10s)",
                    "弱光平均中：センサーを遮ってください（10秒）"));
            calibBtn.setText(Lang.t(lang, "取消校准", "Cancel calibration", "校正を中止"));
        } else if (calPhase == 2) {
            calibInfo.setText(Lang.t(lang, "弱光完成。请用手电照射，点“开始强光平均”。",
                    "Low light done. Shine a light, then start high average.",
                    "弱光完了。ライトを当てて強光平均を開始。"));
            calibBtn.setText(Lang.t(lang, "开始强光平均", "Start high average", "強光平均を開始"));
        } else if (calPhase == 3) {
            calibInfo.setText(Lang.t(lang, "强光平均中：请保持手电照射（10 秒）",
                    "Averaging high light: keep shining (10s)",
                    "強光平均中：ライトを当て続けてください（10秒）"));
            calibBtn.setText(Lang.t(lang, "取消校准", "Cancel calibration", "校正を中止"));
        } else {
            calibInfo.setText(Lang.t(lang, "就绪：先遮住传感器，点“开始自动校准”。",
                    "Ready: cover the sensor and start calibration.",
                    "準備：センサーを遮って校正を開始。"));
            calibBtn.setText(Lang.t(lang, "开始自动校准", "Start auto calibration", "自動校正を開始"));
        }
    }

    private String hms(long sec) {
        long h = sec / 3600, m = (sec / 60) % 60, s = sec % 60;
        if (h > 99) h = 99;
        return String.format(Locale.US, "%02d:%02d:%02d", h, m, s);
    }

    private void pickDateTime() {
        Calendar c = Calendar.getInstance();
        new DatePickerDialog(this, (view, y, m, d) -> {
            new TimePickerDialog(this, (view2, h, min) -> {
                send("TM," + y + "," + (m + 1) + "," + d + "," + h + "," + min + ",0");
            }, c.get(Calendar.HOUR_OF_DAY), c.get(Calendar.MINUTE), true).show();
        }, c.get(Calendar.YEAR), c.get(Calendar.MONTH), c.get(Calendar.DAY_OF_MONTH)).show();
    }

    private void pickScheduleTime(boolean on) {
        int h = on ? onH : offH;
        int m = on ? onM : offM;
        new TimePickerDialog(this, (view, hh, mm) -> {
            if (on) { onH = hh; onM = mm; onS = 0; }
            else { offH = hh; offM = mm; offS = 0; }
            updateTexts();
            sendSchedule();
        }, h, m, true).show();
    }

    private void sendSchedule() {
        if (!connected) {
            setStatus(Lang.t(lang, "请先连接 ATK-BLE02", "Connect ATK-BLE02 first", "先にATK-BLE02へ接続"), false);
            return;
        }
        send("S," + (schedSwitch.isChecked() ? 1 : 0) + ","
                + onH + "," + onM + "," + onS + ","
                + offH + "," + offM + "," + offS);
    }

    private void confirmClear() {
        new AlertDialog.Builder(this)
                .setTitle(Lang.t(lang, "清除全部记录", "Clear all records", "全記録を消去"))
                .setMessage(Lang.t(lang, "不可恢复，确定？", "This cannot be undone. Continue?", "元に戻せません。続行？"))
                .setPositiveButton(Lang.t(lang, "清除", "Clear", "消去"), (d, w) -> send("C"))
                .setNegativeButton(Lang.t(lang, "取消", "Cancel", "取消"), null)
                .show();
    }

    // ---------------- permissions / BLE ----------------

    private boolean has(String p) {
        return Build.VERSION.SDK_INT < 23 || checkSelfPermission(p) == PackageManager.PERMISSION_GRANTED;
    }

    private void ensurePermissions() {
        List<String> req = new ArrayList<>();
        if (Build.VERSION.SDK_INT >= 31) {
            if (!has(android.Manifest.permission.BLUETOOTH_SCAN)) req.add(android.Manifest.permission.BLUETOOTH_SCAN);
            if (!has(android.Manifest.permission.BLUETOOTH_CONNECT)) req.add(android.Manifest.permission.BLUETOOTH_CONNECT);
        } else if (!has(android.Manifest.permission.ACCESS_FINE_LOCATION)) {
            req.add(android.Manifest.permission.ACCESS_FINE_LOCATION);
        }
        if (!req.isEmpty()) {
            requestPermissions(req.toArray(new String[0]), 100);
            setStatus(Lang.t(lang, "等待蓝牙权限…", "Waiting for Bluetooth permission...", "Bluetooth権限待ち…"), false);
        } else {
            startScan();
        }
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions, int[] grantResults) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults);
        if (requestCode == 100) {
            boolean all = grantResults.length > 0;
            for (int r : grantResults) if (r != PackageManager.PERMISSION_GRANTED) all = false;
            if (all) startScan();
            else setStatus("Bluetooth permission denied", false);
        }
    }

    private final ScanCallback scanCallback = new ScanCallback() {
        @Override public void onScanResult(int callbackType, ScanResult result) {
            BluetoothDevice d = result.getDevice();
            String name = null;
            try { name = d.getName(); } catch (SecurityException ignored) {}
            boolean match = name != null &&
                    (name.toUpperCase(Locale.US).contains("ATK") ||
                     name.toUpperCase(Locale.US).contains("BLE02"));
            ScanRecord rec = result.getScanRecord();
            if (!match && rec != null && rec.getServiceUuids() != null) {
                for (ParcelUuid u : rec.getServiceUuids()) {
                    if (SERVICE.equals(u.getUuid())) { match = true; break; }
                }
            }
            if (match) { stopScan(); connect(d); }
        }
        @Override public void onScanFailed(int errorCode) {
            scanning = false;
            setStatus("Scan failed: " + errorCode, false);
        }
    };

    private void startScan() {
        if (adapter == null) { setStatus("BLE not supported", false); return; }
        if (!adapter.isEnabled()) {
            try { startActivityForResult(new Intent(BluetoothAdapter.ACTION_REQUEST_ENABLE), 200); }
            catch (SecurityException e) { setStatus("Bluetooth permission denied", false); }
            return;
        }
        if (connected) return;
        scanner = adapter.getBluetoothLeScanner();
        if (scanner == null) { setStatus("BLE scanner unavailable", false); return; }
        scanning = true;
        setStatus(Lang.t(lang, "扫描 ATK-BLE02…", "Scanning ATK-BLE02...", "ATK-BLE02をスキャン…"), false);
        try { scanner.startScan(scanCallback); }
        catch (SecurityException e) { scanning = false; setStatus("Bluetooth permission denied", false); return; }
        handler.postDelayed(() -> {
            if (scanning) {
                stopScan();
                setStatus(Lang.t(lang, "未找到 ATK-BLE02", "ATK-BLE02 not found", "ATK-BLE02なし"), false);
            }
        }, 12000);
    }

    private void stopScan() {
        scanning = false;
        try { if (scanner != null) scanner.stopScan(scanCallback); } catch (Exception ignored) {}
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == 200) {
            if (adapter != null && adapter.isEnabled()) startScan();
            else setStatus("Bluetooth is off", false);
        }
    }

    private void connect(BluetoothDevice device) {
        setStatus(Lang.t(lang, "连接中…", "Connecting...", "接続中…"), false);
        try { gatt = device.connectGatt(this, false, gattCallback, BluetoothDevice.TRANSPORT_LE); }
        catch (SecurityException e) { setStatus("Bluetooth permission denied", false); }
    }

    private void markReady() {
        if (ready) return;
        ready = true;
        connected = true;
        runOnUiThread(() -> {
            setStatus(Lang.t(lang, "已连接 ATK-BLE02", "Connected to ATK-BLE02", "ATK-BLE02に接続"), true);
            updateTexts();
        });
    }

    private final BluetoothGattCallback gattCallback = new BluetoothGattCallback() {
        @Override public void onConnectionStateChange(BluetoothGatt g, int status, int newState) {
            if (newState == BluetoothProfile.STATE_CONNECTED) {
                runOnUiThread(() -> setStatus("Connected, discovering...", true));
                try { g.discoverServices(); } catch (SecurityException ignored) {}
            } else if (newState == BluetoothProfile.STATE_DISCONNECTED) {
                connected = false;
                ready = false;
                writing = false;
                handler.removeCallbacks(writeTimeout);
                runOnUiThread(() -> {
                    setStatus(Lang.t(lang, "已断开", "Disconnected", "切断"), false);
                    updateTexts();
                });
                try { g.close(); } catch (Exception ignored) {}
                gatt = null;
            }
        }

        @Override public void onServicesDiscovered(BluetoothGatt g, int status) {
            if (status != BluetoothGatt.GATT_SUCCESS) {
                runOnUiThread(() -> setStatus("Service discovery failed", false));
                return;
            }
            BluetoothGattService svc = g.getService(SERVICE);
            if (svc == null) {
                runOnUiThread(() -> setStatus("BLE UART service not found", false));
                return;
            }
            txChar = svc.getCharacteristic(UUID_TX);
            rxChar = svc.getCharacteristic(UUID_RX);
            boolean txOk = txChar != null &&
                    ((txChar.getProperties() & (BluetoothGattCharacteristic.PROPERTY_NOTIFY |
                                                BluetoothGattCharacteristic.PROPERTY_INDICATE)) != 0);
            boolean rxOk = rxChar != null &&
                    ((rxChar.getProperties() & (BluetoothGattCharacteristic.PROPERTY_WRITE |
                                                BluetoothGattCharacteristic.PROPERTY_WRITE_NO_RESPONSE)) != 0);
            if (!txOk || !rxOk) {
                txChar = null;
                rxChar = null;
                for (BluetoothGattCharacteristic c : svc.getCharacteristics()) {
                    int p = c.getProperties();
                    if ((p & (BluetoothGattCharacteristic.PROPERTY_NOTIFY |
                              BluetoothGattCharacteristic.PROPERTY_INDICATE)) != 0 && txChar == null) txChar = c;
                    if ((p & (BluetoothGattCharacteristic.PROPERTY_WRITE |
                              BluetoothGattCharacteristic.PROPERTY_WRITE_NO_RESPONSE)) != 0 && rxChar == null) rxChar = c;
                }
            }
            if (txChar == null || rxChar == null) {
                runOnUiThread(() -> setStatus("BLE TX/RX characteristic missing", false));
                return;
            }
            int tp = txChar.getProperties();
            int rp = rxChar.getProperties();
            txIndicate = ((tp & BluetoothGattCharacteristic.PROPERTY_NOTIFY) == 0)
                    && ((tp & BluetoothGattCharacteristic.PROPERTY_INDICATE) != 0);
            rxWriteType = ((rp & BluetoothGattCharacteristic.PROPERTY_WRITE) != 0)
                    ? BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT
                    : BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE;
            Log.i("LightRecorderBLE", "TX " + txChar.getUuid() + " props=0x" + Integer.toHexString(tp)
                    + " RX " + rxChar.getUuid() + " props=0x" + Integer.toHexString(rp)
                    + " writeType=" + rxWriteType);
            try {
                g.setCharacteristicNotification(txChar, true);
                BluetoothGattDescriptor d = txChar.getDescriptor(CCCD);
                if (d != null) {
                    d.setValue(txIndicate ? BluetoothGattDescriptor.ENABLE_INDICATION_VALUE
                                          : BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE);
                    if (!g.writeDescriptor(d)) {
                        runOnUiThread(() -> setStatus("Enable notify failed", false));
                    } else {
                        handler.postDelayed(() -> {
                            if (gatt == g && !ready) markReady();
                        }, 800);
                    }
                } else {
                    markReady();
                }
            } catch (SecurityException e) {
                runOnUiThread(() -> setStatus("Bluetooth permission denied", false));
            }
        }

        @Override public void onDescriptorWrite(BluetoothGatt g, BluetoothGattDescriptor d, int status) {
            if (status == BluetoothGatt.GATT_SUCCESS) markReady();
            else runOnUiThread(() -> setStatus("CCCD write failed: " + status, false));
        }

        @Override public void onCharacteristicChanged(BluetoothGatt g, BluetoothGattCharacteristic c) {
            byte[] v = c.getValue();
            if (v == null) return;
            rxBuffer.append(new String(v, StandardCharsets.UTF_8));
            int idx;
            while ((idx = rxBuffer.indexOf("\n")) >= 0) {
                String line = rxBuffer.substring(0, idx).replace("\r", "");
                rxBuffer.delete(0, idx + 1);
                handleLine(line);
            }
        }

        @Override public void onCharacteristicWrite(BluetoothGatt g, BluetoothGattCharacteristic c, int status) {
            writing = false;
            handler.removeCallbacks(writeTimeout);
            if (status != BluetoothGatt.GATT_SUCCESS) {
                runOnUiThread(() -> setStatus("BLE write status: " + status, false));
            }
            drainWrite();
        }
    };

    private void handleLine(String line) {
        if (line == null) return;
        String s = line.trim();
        if (s.startsWith("STATE,")) {
            String[] p = s.split(",");
            if (p.length < 31) return;
            runOnUiThread(() -> {
                try {
                    t1 = Integer.parseInt(p[3]);
                    t2 = Integer.parseInt(p[4]);
                    light = Integer.parseInt(p[5]);
                    level = Integer.parseInt(p[6]);
                    rec = Integer.parseInt(p[7]);
                    elapsed = Long.parseLong(p[8]);
                    d0 = Long.parseLong(p[9]);
                    d1 = Long.parseLong(p[10]);
                    d2 = Long.parseLong(p[11]);
                    sched = Integer.parseInt(p[12]);
                    alarm = Integer.parseInt(p[13]);
                    timeValid = Integer.parseInt(p[15]);
                    month = Integer.parseInt(p[16]);
                    day = Integer.parseInt(p[17]);
                    hour = Integer.parseInt(p[18]);
                    minute = Integer.parseInt(p[19]);
                    second = Integer.parseInt(p[20]);
                    histCount = Integer.parseInt(p[22]);
                    onH = Integer.parseInt(p[24]);
                    onM = Integer.parseInt(p[25]);
                    onS = Integer.parseInt(p[26]);
                    offH = Integer.parseInt(p[27]);
                    offM = Integer.parseInt(p[28]);
                    offS = Integer.parseInt(p[29]);
                    calPhase = Integer.parseInt(p[30]);
                    graph.setThresholds(t1, t2);
                    t1Set = t1;
                    t2Set = t2;
                    if (!t1Bar.isPressed()) t1Bar.setProgress(t1);
                    if (!t2Bar.isPressed()) t2Bar.setProgress(t2);
                    updateState();
                } catch (Exception ignored) {}
            });
        } else if (s.startsWith("BEGIN,")) {
            String[] p = s.split(",");
            if (p.length >= 3) runOnUiThread(() -> {
                try { t1 = Integer.parseInt(p[1]); t2 = Integer.parseInt(p[2]); } catch (Exception ignored) {}
                graph.setThresholds(t1, t2);
                graph.clear();
            });
        } else if (s.startsWith("P,")) {
            String[] p = s.split(",");
            if (p.length >= 5) runOnUiThread(() -> {
                try {
                    float t = Float.parseFloat(p[1]);
                    float y = Float.parseFloat(p[2]);
                    t1 = Integer.parseInt(p[3]);
                    t2 = Integer.parseInt(p[4]);
                    graph.setThresholds(t1, t2);
                    graph.addPoint(t, y);
                } catch (Exception ignored) {}
            });
        } else if (s.startsWith("HIST,")) {
            String[] p = s.split(",");
            if (p.length >= 13) runOnUiThread(() -> {
                try {
                    historyInfo.append(String.format(Locale.US,
                            "#%s  %02d-%02d %02d:%02d:%02d   W %s M %s S %s\n",
                            p[1], Integer.parseInt(p[2]), Integer.parseInt(p[3]),
                            Integer.parseInt(p[4]), Integer.parseInt(p[5]), Integer.parseInt(p[6]),
                            hms(Long.parseLong(p[7])), hms(Long.parseLong(p[8])),
                            hms(Long.parseLong(p[9]))));
                } catch (Exception ignored) {}
            });
        } else if (s.startsWith("HIST_END")) {
            runOnUiThread(() -> setStatus(Lang.t(lang, "历史已加载", "History loaded", "履歴を読み込みました"), true));
        } else if (s.startsWith("END,")) {
            runOnUiThread(this::updateState);
        }
    }

    private void send(String s) {
        if (!ready || gatt == null || rxChar == null) {
            setStatus(Lang.t(lang, "正在初始化 BLE，请稍候…", "BLE initializing, please wait...", "BLE初期化中…"), false);
            return;
        }
        writeQueue.add(s);
        drainWrite();
    }

    private void drainWrite() {
        if (!ready || writing || writeQueue.isEmpty() || gatt == null || rxChar == null) return;
        String s = writeQueue.poll();
        if (s == null) return;
        byte[] data = (s + "\r\n").getBytes(StandardCharsets.UTF_8);
        try {
            writing = true;
            int status;
            if (Build.VERSION.SDK_INT >= 33) {
                status = gatt.writeCharacteristic(rxChar, data, rxWriteType);
            } else {
                rxChar.setWriteType(rxWriteType);
                rxChar.setValue(data);
                status = gatt.writeCharacteristic(rxChar)
                        ? BluetoothStatusCodes.SUCCESS : BluetoothGatt.GATT_FAILURE;
            }
            if (status != BluetoothStatusCodes.SUCCESS) {
                writing = false;
                setStatus("BLE write failed (" + status + ")", false);
                return;
            }
            if (rxWriteType == BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE) {
                writing = false;
                handler.postDelayed(this::drainWrite, 30);
            } else {
                handler.postDelayed(writeTimeout, 800);
            }
        } catch (SecurityException e) {
            writing = false;
            setStatus("Bluetooth permission denied", false);
        }
    }

    private void disconnect() {
        connected = false;
        ready = false;
        writing = false;
        handler.removeCallbacks(writeTimeout);
        writeQueue.clear();
        try { if (gatt != null) { gatt.disconnect(); gatt.close(); } } catch (Exception ignored) {}
        gatt = null;
        setStatus(Lang.t(lang, "未连接", "Not connected", "未接続"), false);
        updateTexts();
    }

    private void saveImage() {
        Bitmap bmp = graph.renderBitmap();
        String ts = new SimpleDateFormat("yyyyMMdd_HHmmss", Locale.US)
                .format(new Date(System.currentTimeMillis()));
        String name = "LightRecorder_" + ts + ".png";
        long now = System.currentTimeMillis();
        try {
            ContentValues v = new ContentValues();
            v.put(MediaStore.Images.Media.DISPLAY_NAME, name);
            v.put(MediaStore.Images.Media.MIME_TYPE, "image/png");
            v.put(MediaStore.Images.Media.DATE_TAKEN, now);
            if (Build.VERSION.SDK_INT >= 29) {
                v.put(MediaStore.Images.Media.RELATIVE_PATH,
                        Environment.DIRECTORY_PICTURES + "/LightRecorder");
                v.put(MediaStore.Images.Media.IS_PENDING, 1);
            }
            Uri uri = getContentResolver().insert(MediaStore.Images.Media.EXTERNAL_CONTENT_URI, v);
            if (uri == null) { toast("Save failed"); return; }
            OutputStream os = getContentResolver().openOutputStream(uri);
            if (os == null) { toast("Save failed"); return; }
            bmp.compress(Bitmap.CompressFormat.PNG, 100, os);
            os.close();
            if (Build.VERSION.SDK_INT >= 29) {
                ContentValues done = new ContentValues();
                done.put(MediaStore.Images.Media.IS_PENDING, 0);
                getContentResolver().update(uri, done, null, null);
            }
            toast(Lang.t(lang, "已保存：Pictures/LightRecorder/" + name,
                    "Saved: Pictures/LightRecorder/" + name,
                    "保存：Pictures/LightRecorder/" + name));
        } catch (Exception e) {
            toast(Lang.t(lang, "保存失败：", "Save failed: ", "保存失敗：") + e.getMessage());
        }
    }

    private void toast(String s) {
        Toast.makeText(this, s, Toast.LENGTH_LONG).show();
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        try { if (gatt != null) { gatt.disconnect(); gatt.close(); } } catch (Exception ignored) {}
        gatt = null;
        connected = false;
    }
}
