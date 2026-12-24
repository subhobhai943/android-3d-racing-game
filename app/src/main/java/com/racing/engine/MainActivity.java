package com.racing.engine;

import android.app.Activity;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.opengl.GLSurfaceView;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.Window;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;

import java.util.Locale;

public class MainActivity extends Activity {
    private static final int STATE_MENU = 0;
    private static final int STATE_RACING = 2;
    private static final int STATE_PAUSED = 3;
    private static final int STATE_FINISHED = 4;

    private GLSurfaceView glSurfaceView;
    private RacingRenderer renderer;

    private TextView speedText;
    private TextView lapText;
    private TextView timeText;
    private TextView statusText;
    private TextView carNameText;

    private LinearLayout menuOverlay;
    private LinearLayout racingControlsLeft;
    private LinearLayout racingControlsRight;
    private LinearLayout topButtons;
    private Button pauseButton;

    private volatile boolean ctrlLeft;
    private volatile boolean ctrlRight;
    private volatile boolean ctrlGas;
    private volatile boolean ctrlBrake;

    private Handler uiHandler;
    private Runnable hudUpdater;

    static {
        System.loadLibrary("racing_engine");
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        requestWindowFeature(Window.FEATURE_NO_TITLE);
        getWindow().setFlags(
            WindowManager.LayoutParams.FLAG_FULLSCREEN,
            WindowManager.LayoutParams.FLAG_FULLSCREEN
        );
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);

        FrameLayout root = new FrameLayout(this);
        root.setBackgroundColor(Color.BLACK);

        glSurfaceView = new GLSurfaceView(this);
        glSurfaceView.setEGLContextClientVersion(3);
        glSurfaceView.setPreserveEGLContextOnPause(true);

        renderer = new RacingRenderer(getAssets());
        glSurfaceView.setRenderer(renderer);

        glSurfaceView.setOnTouchListener((v, event) -> renderer.handleTouchEvent(event));
        root.addView(glSurfaceView);

        setupHUD(root);
        setContentView(root);

        uiHandler = new Handler(Looper.getMainLooper());
        hudUpdater = new Runnable() {
            @Override
            public void run() {
                updateHUD();
                uiHandler.postDelayed(this, 80);
            }
        };
    }

    private int dp(int value) {
        return (int) TypedValue.applyDimension(
            TypedValue.COMPLEX_UNIT_DIP, value, getResources().getDisplayMetrics()
        );
    }

    private GradientDrawable pillBg(int color, int strokeColor) {
        GradientDrawable gd = new GradientDrawable();
        gd.setColor(color);
        gd.setCornerRadius(dp(14));
        gd.setStroke(dp(1), strokeColor);
        return gd;
    }

    private Button makeControlButton(String label, int bgColor, int sizeW, int sizeH) {
        Button btn = new Button(this);
        btn.setText(label);
        btn.setTextColor(Color.WHITE);
        btn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 18);
        btn.setTypeface(Typeface.DEFAULT_BOLD);
        btn.setAllCaps(false);
        btn.setBackground(pillBg(bgColor, 0x66FFFFFF));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(dp(sizeW), dp(sizeH));
        lp.setMargins(dp(6), dp(6), dp(6), dp(6));
        btn.setLayoutParams(lp);
        return btn;
    }

    private void pushControls() {
        glSurfaceView.queueEvent(() -> renderer.setControls(ctrlLeft, ctrlRight, ctrlGas, ctrlBrake));
    }

    private void bindHoldButton(Button btn, int kind) {
        btn.setOnTouchListener((v, event) -> {
            int action = event.getActionMasked();
            boolean down = (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN);
            boolean up = (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP
                          || action == MotionEvent.ACTION_CANCEL);
            if (down || up) {
                boolean active = down;
                if (kind == 0) ctrlLeft = active;
                else if (kind == 1) ctrlRight = active;
                else if (kind == 2) ctrlGas = active;
                else if (kind == 3) ctrlBrake = active;
                btn.setAlpha(active ? 1.0f : 0.78f);
                pushControls();
                return true;
            }
            return true;
        });
        btn.setAlpha(0.78f);
    }

    private void setupHUD(FrameLayout root) {
        int pad = dp(16);

        // Lap display (top-left)
        lapText = new TextView(this);
        lapText.setTextSize(TypedValue.COMPLEX_UNIT_SP, 20);
        lapText.setTypeface(Typeface.DEFAULT_BOLD);
        lapText.setTextColor(Color.WHITE);
        lapText.setShadowLayer(4, 2, 2, Color.BLACK);
        lapText.setPadding(pad, pad, pad, pad);
        FrameLayout.LayoutParams lapParams = new FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.WRAP_CONTENT,
            FrameLayout.LayoutParams.WRAP_CONTENT,
            Gravity.TOP | Gravity.START
        );
        root.addView(lapText, lapParams);

        // Time display (top-center)
        timeText = new TextView(this);
        timeText.setTextSize(TypedValue.COMPLEX_UNIT_SP, 22);
        timeText.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        timeText.setTextColor(Color.WHITE);
        timeText.setShadowLayer(4, 2, 2, Color.BLACK);
        timeText.setPadding(pad, pad, pad, pad);
        FrameLayout.LayoutParams timeParams = new FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.WRAP_CONTENT,
            FrameLayout.LayoutParams.WRAP_CONTENT,
            Gravity.TOP | Gravity.CENTER_HORIZONTAL
        );
        root.addView(timeText, timeParams);

        // Top-right Pause / Restart buttons
        topButtons = new LinearLayout(this);
        topButtons.setOrientation(LinearLayout.HORIZONTAL);
        topButtons.setPadding(pad / 2, pad / 2, pad / 2, pad / 2);

        pauseButton = makeControlButton("PAUSE", 0x99222222, 86, 44);
        pauseButton.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12);
        pauseButton.setOnClickListener(v -> {
            int st = renderer.getGameState();
            if (st == STATE_RACING) {
                glSurfaceView.queueEvent(() -> renderer.pauseGame());
            } else if (st == STATE_PAUSED) {
                glSurfaceView.queueEvent(() -> renderer.resumeGame());
            }
        });
        topButtons.addView(pauseButton);

        Button restartButton = makeControlButton("RESET", 0x99552222, 86, 44);
        restartButton.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12);
        restartButton.setOnClickListener(v -> {
            ctrlLeft = ctrlRight = ctrlGas = ctrlBrake = false;
            glSurfaceView.queueEvent(() -> renderer.startRace());
        });
        topButtons.addView(restartButton);

        FrameLayout.LayoutParams topBtnParams = new FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.WRAP_CONTENT,
            FrameLayout.LayoutParams.WRAP_CONTENT,
            Gravity.TOP | Gravity.END
        );
        root.addView(topButtons, topBtnParams);

        // Speedometer (bottom-center)
        speedText = new TextView(this);
        speedText.setTextSize(TypedValue.COMPLEX_UNIT_SP, 28);
        speedText.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        speedText.setTextColor(0xFFFFEE66);
        speedText.setShadowLayer(6, 2, 2, Color.BLACK);
        speedText.setPadding(pad, pad / 2, pad, pad);
        FrameLayout.LayoutParams speedParams = new FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.WRAP_CONTENT,
            FrameLayout.LayoutParams.WRAP_CONTENT,
            Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL
        );
        root.addView(speedText, speedParams);

        // Center status banner
        statusText = new TextView(this);
        statusText.setTextSize(TypedValue.COMPLEX_UNIT_SP, 36);
        statusText.setTypeface(Typeface.DEFAULT_BOLD);
        statusText.setTextColor(0xFFFFEE44);
        statusText.setShadowLayer(8, 3, 3, Color.BLACK);
        statusText.setGravity(Gravity.CENTER);
        FrameLayout.LayoutParams statusParams = new FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.WRAP_CONTENT,
            FrameLayout.LayoutParams.WRAP_CONTENT,
            Gravity.CENTER
        );
        root.addView(statusText, statusParams);

        // Menu overlay (bottom of screen so the 3D car showcase is clearly visible)
        menuOverlay = new LinearLayout(this);
        menuOverlay.setOrientation(LinearLayout.VERTICAL);
        menuOverlay.setGravity(Gravity.CENTER_HORIZONTAL);
        menuOverlay.setPadding(pad, pad / 2, pad, dp(24));

        carNameText = new TextView(this);
        carNameText.setText("Redemoinho 22");
        carNameText.setTextSize(TypedValue.COMPLEX_UNIT_SP, 20);
        carNameText.setTypeface(Typeface.DEFAULT_BOLD);
        carNameText.setTextColor(Color.WHITE);
        carNameText.setShadowLayer(5, 2, 2, Color.BLACK);
        carNameText.setPadding(0, 0, 0, dp(8));
        menuOverlay.addView(carNameText);

        LinearLayout menuButtons = new LinearLayout(this);
        menuButtons.setOrientation(LinearLayout.HORIZONTAL);
        menuButtons.setGravity(Gravity.CENTER);

        Button nextCarBtn = makeControlButton("NEXT CAR", 0xCC224477, 140, 54);
        nextCarBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15);
        nextCarBtn.setOnClickListener(v -> glSurfaceView.queueEvent(() -> renderer.nextCar()));
        menuButtons.addView(nextCarBtn);

        Button raceBtn = makeControlButton("START RACE", 0xDD1A8A3E, 160, 54);
        raceBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16);
        raceBtn.setOnClickListener(v -> {
            ctrlLeft = ctrlRight = ctrlGas = ctrlBrake = false;
            glSurfaceView.queueEvent(() -> renderer.startRace());
        });
        menuButtons.addView(raceBtn);

        menuOverlay.addView(menuButtons);
        FrameLayout.LayoutParams menuParams = new FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.WRAP_CONTENT,
            FrameLayout.LayoutParams.WRAP_CONTENT,
            Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL
        );
        root.addView(menuOverlay, menuParams);

        // Steering buttons (bottom-left)
        racingControlsLeft = new LinearLayout(this);
        racingControlsLeft.setOrientation(LinearLayout.HORIZONTAL);
        racingControlsLeft.setPadding(pad, 0, 0, pad);

        Button leftBtn = makeControlButton("<", 0x88111111, 78, 78);
        Button rightBtn = makeControlButton(">", 0x88111111, 78, 78);
        leftBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 28);
        rightBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 28);
        bindHoldButton(leftBtn, 0);
        bindHoldButton(rightBtn, 1);
        racingControlsLeft.addView(leftBtn);
        racingControlsLeft.addView(rightBtn);

        FrameLayout.LayoutParams leftCtrlParams = new FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.WRAP_CONTENT,
            FrameLayout.LayoutParams.WRAP_CONTENT,
            Gravity.BOTTOM | Gravity.START
        );
        root.addView(racingControlsLeft, leftCtrlParams);

        // Brake / Gas buttons (bottom-right)
        racingControlsRight = new LinearLayout(this);
        racingControlsRight.setOrientation(LinearLayout.HORIZONTAL);
        racingControlsRight.setPadding(0, 0, pad, pad);

        Button brakeBtn = makeControlButton("BRAKE", 0x99992222, 90, 78);
        Button gasBtn = makeControlButton("GAS", 0x991B8A3A, 96, 78);
        brakeBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15);
        gasBtn.setTextSize(TypedValue.COMPLEX_UNIT_SP, 17);
        bindHoldButton(brakeBtn, 3);
        bindHoldButton(gasBtn, 2);
        racingControlsRight.addView(brakeBtn);
        racingControlsRight.addView(gasBtn);

        FrameLayout.LayoutParams rightCtrlParams = new FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.WRAP_CONTENT,
            FrameLayout.LayoutParams.WRAP_CONTENT,
            Gravity.BOTTOM | Gravity.END
        );
        root.addView(racingControlsRight, rightCtrlParams);
    }

    private void updateHUD() {
        if (renderer == null) return;

        int state = renderer.getGameState();
        float speedKmh = renderer.getCurrentSpeed() * 3.6f;
        int totalLaps = Math.max(1, renderer.getTotalLaps());
        int lapDisplay = Math.min(renderer.getCurrentLap() + 1, totalLaps);
        float raceTime = renderer.getRaceTime();
        int minutes = (int) (raceTime / 60);
        float seconds = raceTime % 60;
        String formattedTime = String.format(Locale.US, "%d:%05.2f", minutes, seconds);

        carNameText.setText(renderer.getCarName());
        speedText.setText(String.format(Locale.US, "%d km/h", Math.round(speedKmh)));
        lapText.setText(String.format(Locale.US, "LAP %d/%d", lapDisplay, totalLaps));
        timeText.setText(formattedTime);

        boolean inMenu = (state == STATE_MENU);
        boolean inRace = (state == STATE_RACING);
        boolean isPaused = (state == STATE_PAUSED);
        boolean isFinished = (state == STATE_FINISHED);

        menuOverlay.setVisibility(inMenu ? View.VISIBLE : View.GONE);
        racingControlsLeft.setVisibility(inRace ? View.VISIBLE : View.GONE);
        racingControlsRight.setVisibility(inRace ? View.VISIBLE : View.GONE);
        topButtons.setVisibility((inRace || isPaused) ? View.VISIBLE : View.GONE);
        speedText.setVisibility(inRace ? View.VISIBLE : View.GONE);
        lapText.setVisibility((inRace || isPaused || isFinished) ? View.VISIBLE : View.GONE);
        timeText.setVisibility((inRace || isPaused || isFinished) ? View.VISIBLE : View.GONE);
        pauseButton.setText(isPaused ? "RESUME" : "PAUSE");

        if (isPaused) {
            statusText.setText("PAUSED");
            statusText.setVisibility(View.VISIBLE);
        } else if (isFinished) {
            statusText.setText("FINISH!\n" + formattedTime + "\nTAP TO RACE AGAIN");
            statusText.setVisibility(View.VISIBLE);
        } else {
            statusText.setVisibility(View.GONE);
        }
    }

    @Override
    protected void onPause() {
        super.onPause();
        if (uiHandler != null) uiHandler.removeCallbacks(hudUpdater);
        ctrlLeft = ctrlRight = ctrlGas = ctrlBrake = false;
        if (glSurfaceView != null && renderer != null) {
            glSurfaceView.queueEvent(() -> {
                renderer.setControls(false, false, false, false);
                renderer.pauseGame();
            });
            glSurfaceView.onPause();
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (glSurfaceView != null) glSurfaceView.onResume();
        if (uiHandler != null) uiHandler.post(hudUpdater);
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        if (uiHandler != null) uiHandler.removeCallbacks(hudUpdater);
    }
}
