package com.clt.lightremote;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.DashPathEffect;
import android.graphics.Paint;
import android.graphics.Path;
import android.view.View;

import java.text.SimpleDateFormat;
import java.util.ArrayList;
import java.util.Date;
import java.util.Locale;

/** 蓝牙数据点图：散点 + T1/T2 虚线 + 线性拟合，可导出图片。 */
public class GraphView extends View {
    public static class Pt {
        public final float t;
        public final float y;
        Pt(float t, float y) { this.t = t; this.y = y; }
    }

    public static class Fit {
        public final double a;
        public final double b;
        public final double r2;
        Fit(double a, double b, double r2) { this.a = a; this.b = b; this.r2 = r2; }
    }

    private final ArrayList<Pt> pts = new ArrayList<>();
    private int t1 = 800;
    private int t2 = 2500;
    private Fit fit;
    private String emptyText = "";
    private String header = "LightRecorder";

    public GraphView(Context c) {
        super(c);
        setBackgroundColor(Color.rgb(10, 16, 32));
        setFocusable(false);
    }

    public void setHeader(String s) { header = s; invalidate(); }
    public void setEmptyText(String s) { emptyText = s; invalidate(); }
    public void setThresholds(int a, int b) { t1 = a; t2 = b; invalidate(); }
    public void clear() { pts.clear(); fit = null; invalidate(); }
    public Fit getFit() { return fit; }
    public int getCount() { return pts.size(); }

    public void addPoint(float t, float y) {
        if (Float.isNaN(t) || Float.isNaN(y)) return;
        pts.add(new Pt(t, Math.max(0, Math.min(4095, y))));
        if (pts.size() > 6000) pts.remove(0);
        computeFit();
        invalidate();
    }

    private void computeFit() {
        int n = pts.size();
        if (n < 2) { fit = null; return; }
        double sx = 0, sy = 0, sxx = 0, sxy = 0;
        for (Pt p : pts) {
            sx += p.t; sy += p.y; sxx += p.t * p.t; sxy += p.t * p.y;
        }
        double den = n * sxx - sx * sx;
        if (Math.abs(den) < 1e-9) { fit = null; return; }
        double a = (n * sxy - sx * sy) / den;
        double b = (sy - a * sx) / n;
        double my = sy / n;
        double ssr = 0, sst = 0;
        for (Pt p : pts) {
            double e = p.y - (a * p.t + b);
            ssr += e * e;
            sst += (p.y - my) * (p.y - my);
        }
        double r2 = sst < 1e-9 ? 1 : Math.max(0, 1 - ssr / sst);
        fit = new Fit(a, b, r2);
    }

    @Override
    protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        drawGraph(canvas, getWidth(), getHeight(), false);
    }

    /** 生成 1200x760 的 PNG 用位图，顶部/底部带 Android 系统时间。 */
    public Bitmap renderBitmap() {
        int W = 1200, H = 760;
        Bitmap bmp = Bitmap.createBitmap(W, H, Bitmap.Config.ARGB_8888);
        Canvas c = new Canvas(bmp);
        c.drawColor(Color.rgb(10, 16, 32));
        drawGraph(c, W, H, true);
        return bmp;
    }

    private void drawGraph(Canvas c, int W, int H, boolean export) {
        if (W < 40 || H < 40) return;

        float left = export ? 100 : 52;
        float right = export ? 50 : 18;
        float top = export ? 120 : 18;
        float bottom = export ? 105 : 38;
        float pw = W - left - right;
        float ph = H - top - bottom;

        Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        p.setStyle(Paint.Style.FILL);
        c.drawRect(0, 0, W, H, colorPaint(10, 16, 32));

        if (export) {
            Paint tp = colorPaint(229, 238, 252);
            tp.setTextSize(38);
            tp.setFakeBoldText(true);
            c.drawText(header, 40, 54, tp);
            tp.setTextSize(22);
            tp.setFakeBoldText(false);
            tp.setColor(Color.rgb(145, 163, 192));
            String now = new SimpleDateFormat("yyyy-MM-dd HH:mm:ss", Locale.US)
                    .format(new Date(System.currentTimeMillis()));
            c.drawText("Android time: " + now, 40, 90, tp);
        }

        float maxT = 5;
        for (Pt q : pts) maxT = Math.max(maxT, q.t);
        float xmax = (float)Math.ceil(maxT * 1.05);

        Paint grid = colorPaint(27, 42, 69);
        grid.setStrokeWidth(export ? 1.5f : 1f);
        Paint label = colorPaint(128, 148, 181);
        label.setTextSize(export ? 22 : 11);

        for (int i = 0; i <= 5; i++) {
            float y = top + ph * i / 5f;
            c.drawLine(left, y, left + pw, y, grid);
            int v = Math.round(4095 * (1 - i / 5f));
            c.drawText(String.valueOf(v), 8, y + label.getTextSize() * 0.35f, label);
        }
        for (int i = 0; i <= 5; i++) {
            float x = left + pw * i / 5f;
            c.drawLine(x, top, x, top + ph, grid);
            String v = String.valueOf(Math.round(xmax * i / 5f));
            c.drawText(v, x - label.getTextSize() * 0.6f, top + ph + label.getTextSize() + 8, label);
        }

        label.setColor(Color.rgb(128, 148, 181));
        c.drawText("time / s", left + pw / 2 - label.getTextSize() * 2, H - 8, label);
        c.drawText("light ADC", left, export ? 112 : 13, label);

        drawThreshold(c, t1, "T1", Color.rgb(251, 191, 36), left, top, pw, ph, export);
        drawThreshold(c, t2, "T2", Color.rgb(245, 158, 11), left, top, pw, ph, export);

        if (fit != null) {
            Paint fp = colorPaint(251, 113, 133);
            fp.setStrokeWidth(export ? 4 : 2);
            fp.setStyle(Paint.Style.STROKE);
            float y0 = (float)(fit.a * 0 + fit.b);
            float y1 = (float)(fit.a * xmax + fit.b);
            c.drawLine(left, yOf(y0, top, ph), left + pw, yOf(y1, top, ph), fp);
        }

        if (pts.isEmpty()) {
            Paint ep = colorPaint(100, 116, 139);
            ep.setTextSize(export ? 30 : 13);
            c.drawText(emptyText, left + 20, top + ph / 2, ep);
        } else {
            Paint pp = colorPaint(103, 232, 249);
            float r = export ? 5 : 2.6f;
            for (Pt q : pts) {
                float x = left + (q.t / xmax) * pw;
                float y = yOf(q.y, top, ph);
                c.drawCircle(x, y, r, pp);
            }
        }

        Paint frame = colorPaint(51, 65, 95);
        frame.setStyle(Paint.Style.STROKE);
        frame.setStrokeWidth(export ? 2 : 1);
        c.drawRect(left, top, left + pw, top + ph, frame);

        if (export) {
            Paint fp = colorPaint(74, 222, 128);
            fp.setTextSize(24);
            String eq = fit == null ? "y = --" :
                    String.format(Locale.US, "fit: y = %.3f x + %.1f    R2 = %.5f",
                            fit.a, fit.b, fit.r2);
            c.drawText(eq, 40, H - 36, fp);
        }
    }

    private void drawThreshold(Canvas c, int value, String name, int color,
                               float left, float top, float pw, float ph, boolean export) {
        if (value <= 0 || value >= 4095) return;
        float y = yOf(value, top, ph);
        Paint p = colorPaint(color);
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(export ? 2 : 1.2f);
        p.setPathEffect(new DashPathEffect(new float[]{export ? 12 : 6, export ? 8 : 5}, 0));
        c.drawLine(left, y, left + pw, y, p);
        p.setStyle(Paint.Style.FILL);
        p.setTextSize(export ? 24 : 11);
        c.drawText(name, left + pw - (export ? 34 : 18), y - 6, p);
    }

    private float yOf(double value, float top, float ph) {
        double v = Math.max(0, Math.min(4095, value));
        return (float)(top + ph - (v / 4095.0) * ph);
    }

    private Paint colorPaint(int r, int g, int b) {
        return colorPaint(Color.rgb(r, g, b));
    }

    private Paint colorPaint(int color) {
        Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        p.setColor(color);
        p.setStyle(Paint.Style.FILL);
        return p;
    }
}
