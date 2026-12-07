package com.vo.overlay;

import android.app.Activity;
import android.app.Application;
import android.graphics.PixelFormat;
import android.opengl.GLSurfaceView;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.view.MotionEvent;
import android.view.ViewGroup;

import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.util.Map;

import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

/**
 * Owns a transparent GL surface dedicated to ImGui. Because this surface is
 * separate from the game's rendering surface, capture exclusion affects only
 * ImGui and leaves the game visible in screenshots and recordings.
 */
public final class OverlayBridge {
    private static final String TAG = "VOOverlay";


    private static final Handler MAIN = new Handler(Looper.getMainLooper());

    private static OverlayView sView;
    private static Activity sActivity;
    private static boolean sAttachPending;
    private static boolean sLifecycleRegistered;

    /** 诊断：最近一次失败的详细原因（供 native 读取） */

    // 60 FPS：与绝大多数游戏刷新节奏一致，拖动/滚动不会顿。
    // 如果想要跟满屏刷新（120Hz），改成 8L。
    private static final long FRAME_INTERVAL_MS = 16L;
    private static boolean sFrameLoopRunning;
    private static final Runnable FRAME_TICK = new Runnable() {
        @Override
        public void run() {
            final OverlayView view = sView;
            if (!sFrameLoopRunning || view == null || view.getParent() == null) {
                return;
            }
            view.requestRender();
            MAIN.postDelayed(this, FRAME_INTERVAL_MS);
        }
    };

    private static native void nativeSurfaceCreated();
    private static native void nativeSurfaceChanged(int width, int height);
    private static native void nativeDrawFrame();

    /** Called repeatedly by native code until the overlay is attached. */
    public static boolean bootstrap() {
        if (isAttached()) {
            return true;
        }

        final Activity activity = currentActivity();
        if (activity == null) {
            return false;
        }

        synchronized (OverlayBridge.class) {
            if (!sAttachPending) {
                sAttachPending = true;
                MAIN.post(new Runnable() {
                    @Override
                    public void run() {
                        attach(activity);
                    }
                });
            }
        }
        return false;
    }

    public static boolean isAttached() {
        final OverlayView view = sView;
        return view != null && view.getParent() != null;
    }

    private static void attach(Activity activity) {
        try {
            if (isAttached()) {
                sAttachPending = false;
                return;
            }

            final OverlayView view = new OverlayView(activity);
            view.setEGLContextClientVersion(3);
            view.setEGLConfigChooser(8, 8, 8, 8, 0, 0);
            view.getHolder().setFormat(PixelFormat.TRANSLUCENT);
            view.setZOrderOnTop(true);
            view.setPreserveEGLContextOnPause(true);
            view.setClickable(false);
            view.setFocusable(false);
            view.setFocusableInTouchMode(false);
            view.setRenderer(new Renderer());
            view.setRenderMode(GLSurfaceView.RENDERMODE_WHEN_DIRTY);

            final ViewGroup decor = (ViewGroup) activity.getWindow().getDecorView();
            decor.addView(view, new ViewGroup.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT,
                    ViewGroup.LayoutParams.MATCH_PARENT));

            sActivity = activity;
            sView = view;
            sAttachPending = false;
            registerLifecycleCallbacks(activity);
            startFrameLoop();
            Log.i(TAG, "independent ImGui surface attached");
        } catch (Throwable error) {
            sAttachPending = false;
            Log.e(TAG, "attach failed", error);
        }
    }

    private static Activity currentActivity() {
        // Unity exposes its current activity directly. This is the most stable path here.
        try {
            final Class<?> unityPlayer = Class.forName("com.unity3d.player.UnityPlayer");
            final Field current = unityPlayer.getField("currentActivity");
            final Object value = current.get(null);
            if (value instanceof Activity) {
                return (Activity) value;
            }
        } catch (Throwable ignored) {
            // Fall through to the framework-compatible lookup.
        }

        try {
            final Class<?> activityThread = Class.forName("android.app.ActivityThread");
            final Object thread = activityThread.getMethod("currentActivityThread").invoke(null);
            if (thread == null) {
                return null;
            }

            final Field activitiesField = activityThread.getDeclaredField("mActivities");
            activitiesField.setAccessible(true);
            final Map<?, ?> activities = (Map<?, ?>) activitiesField.get(thread);
            if (activities == null) {
                return null;
            }

            for (Object record : activities.values()) {
                if (record == null) {
                    continue;
                }
                final Class<?> recordClass = record.getClass();
                final Field pausedField = recordClass.getDeclaredField("paused");
                pausedField.setAccessible(true);
                if (pausedField.getBoolean(record)) {
                    continue;
                }
                final Field activityField = recordClass.getDeclaredField("activity");
                activityField.setAccessible(true);
                final Object value = activityField.get(record);
                if (value instanceof Activity) {
                    return (Activity) value;
                }
            }
        } catch (Throwable error) {
            Log.w(TAG, "currentActivity lookup failed", error);
        }
        return null;
    }
    private static void registerLifecycleCallbacks(Activity activity) {
        if (sLifecycleRegistered) {
            return;
        }
        final Application application = activity.getApplication();
        if (application == null) {
            return;
        }

        application.registerActivityLifecycleCallbacks(
                new Application.ActivityLifecycleCallbacks() {
                    @Override
                    public void onActivityResumed(Activity resumed) {
                        if (resumed == sActivity && sView != null) {
                            sView.onResume();
                            startFrameLoop();
                        }
                    }

                    @Override
                    public void onActivityPaused(Activity paused) {
                        if (paused == sActivity && sView != null) {
                            stopFrameLoop();
                            sView.onPause();
                        }
                    }

                    @Override public void onActivityCreated(Activity a, Bundle b) {}
                    @Override public void onActivityStarted(Activity a) {}
                    @Override public void onActivityStopped(Activity a) {}
                    @Override public void onActivitySaveInstanceState(Activity a, Bundle b) {}
                    @Override public void onActivityDestroyed(Activity a) {}
                });
        sLifecycleRegistered = true;
    }
    private static void startFrameLoop() {
        if (sFrameLoopRunning) {
            return;
        }
        sFrameLoopRunning = true;
        MAIN.removeCallbacks(FRAME_TICK);
        MAIN.post(FRAME_TICK);
    }
    private static void stopFrameLoop() {
        sFrameLoopRunning = false;
        MAIN.removeCallbacks(FRAME_TICK);
    }

    /** 把触摸事件转发给下层游戏（ImGui 没接住时用） */
    private static void forwardToGame(final Activity act, final MotionEvent event) {
        if (act == null) return;
        try {
            final android.view.View content = act.findViewById(android.R.id.content);
            if (content == null) return;
            final MotionEvent copy = MotionEvent.obtain(event);
            content.dispatchTouchEvent(copy);
            copy.recycle();
        } catch (Throwable ignored) {
        }
    }

    private static final class OverlayView extends GLSurfaceView {
        OverlayView(Activity activity) {
            super(activity);
        }

        @Override
        public boolean onTouchEvent(MotionEvent event) {
            // 注意：这里是「全屏覆盖层」，必须自己吃下 DOWN 事件，
            // 否则 Android 不会再派发后续 MOVE / UP 给我们，
            // 表现为 ImGui 收到点击但拖不动（触摸被下层游戏接走）。
            //
            // 做法：
            //   DOWN  —— 先给 native 判定，无论是否命中都返回 true 抢占序列
            //   MOVE  —— 持续转发
            //   UP/CANCEL —— 转发后释放
            final int action = event.getActionMasked();
            final boolean eaten = nativeTouch(action, event.getX(), event.getY());

            // native 没接住 → 原样转发给游戏，避免 UI 区域外的操作失效
            if (!eaten) {
                forwardToGame(sActivity, event);
            }

            if (action == MotionEvent.ACTION_DOWN) {
                return true;          // 抢占触摸序列，保证后续 MOVE/UP 能收到
            }
            return true;
        }
    }

    private static final class Renderer implements GLSurfaceView.Renderer {
        @Override
        public void onSurfaceCreated(GL10 gl, EGLConfig config) {
            nativeSurfaceCreated();
        }

        @Override
        public void onSurfaceChanged(GL10 gl, int width, int height) {
            nativeSurfaceChanged(width, height);
        }

        @Override
        public void onDrawFrame(GL10 gl) {
            nativeDrawFrame();
        }
    }


    // ============================================================
    // 以下为整合时补充：触摸分发与软键盘
    // 原版把触摸完全交给 native 层，但我们的 ImGui 需要触摸坐标，
    // 所以在这里补一条 native 回调。
    // ============================================================

    private static native boolean nativeTouch(int action, float x, float y);
    private static native void nativeImeText(String text);

    private static android.widget.EditText sHiddenEdit;

    /** 弹出软键盘 */
    public static void showKeyboard(final String initialText) {
        final Activity act = sActivity != null ? sActivity : currentActivity();
        if (act == null) return;

        act.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                try {
                    if (sHiddenEdit == null) {
                        sHiddenEdit = new android.widget.EditText(act);
                        sHiddenEdit.setAlpha(0.01f);
                        sHiddenEdit.setBackgroundColor(0x00000000);
                        sHiddenEdit.addTextChangedListener(new android.text.TextWatcher() {
                            @Override public void beforeTextChanged(CharSequence s, int st, int c, int a) {}
                            @Override public void onTextChanged(CharSequence s, int st, int b, int c) {}
                            @Override public void afterTextChanged(android.text.Editable s) {
                                nativeImeText(s.toString());
                            }
                        });
                        ViewGroup root = (ViewGroup) act.getWindow().getDecorView();
                        root.addView(sHiddenEdit, new ViewGroup.LayoutParams(1, 1));
                    }
                    sHiddenEdit.setText(initialText == null ? "" : initialText);
                    sHiddenEdit.setSelection(sHiddenEdit.getText().length());
                    sHiddenEdit.requestFocus();
                    android.view.inputmethod.InputMethodManager imm =
                        (android.view.inputmethod.InputMethodManager)
                            act.getSystemService(android.content.Context.INPUT_METHOD_SERVICE);
                    imm.showSoftInput(sHiddenEdit,
                            android.view.inputmethod.InputMethodManager.SHOW_IMPLICIT);
                } catch (Throwable t) {
                    Log.w(TAG, "showKeyboard failed", t);
                }
            }
        });
    }

    /** 收起软键盘 */
    public static void hideKeyboard() {
        final Activity act = sActivity != null ? sActivity : currentActivity();
        if (act == null) return;
        act.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                try {
                    if (sHiddenEdit != null) {
                        android.view.inputmethod.InputMethodManager imm =
                            (android.view.inputmethod.InputMethodManager)
                                act.getSystemService(android.content.Context.INPUT_METHOD_SERVICE);
                        imm.hideSoftInputFromWindow(sHiddenEdit.getWindowToken(), 0);
                    }
                } catch (Throwable t) {
                }
            }
        });
    }

    private OverlayBridge() {}
}
