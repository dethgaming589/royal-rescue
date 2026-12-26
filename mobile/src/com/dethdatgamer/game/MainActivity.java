package com.dethdatgamer.game;

import android.app.Activity;
import android.os.Build;
import android.os.Bundle;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowManager;
import android.webkit.JavascriptInterface;
import android.webkit.WebResourceRequest;
import android.webkit.WebResourceResponse;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import java.io.ByteArrayInputStream;
import java.io.IOException;
import org.json.JSONObject;

/** A full-screen page that runs the game from the files inside the app. No internet needed. */
public class MainActivity extends Activity {
    private static final String HOME = "https://appassets.androidplatform.net/";
    private WebView web;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if (Build.VERSION.SDK_INT >= 28) {      // use the whole screen, next to the camera hole too
            try {
                WindowManager.LayoutParams p = getWindow().getAttributes();
                WindowManager.LayoutParams.class.getField("layoutInDisplayCutoutMode").setInt(p, 1);
                getWindow().setAttributes(p);
            } catch (ReflectiveOperationException old) {
                // then the strip beside the hole stays dark
            }
        }
        web = new WebView(this);
        web.setBackgroundColor(0xff0c041c);
        WebSettings s = web.getSettings();
        s.setJavaScriptEnabled(true);
        s.setDomStorageEnabled(true);          // saved games and high scores
        s.setMediaPlaybackRequiresUserGesture(false);
        s.setAllowFileAccess(false);
        s.setTextZoom(100);
        web.setWebViewClient(new WebViewClient() {
            @Override
            public WebResourceResponse shouldInterceptRequest(WebView v, WebResourceRequest r) {
                String url = r.getUrl().toString();
                if (url.startsWith(HOME)) {
                    String path = r.getUrl().getPath().substring(1);
                    try {
                        return new WebResourceResponse(type(path), null, getAssets().open("web/" + path));
                    } catch (IOException missing) {
                        // falls through to "not found"
                    }
                }
                return new WebResourceResponse("text/plain", "utf-8", 404, "Not Found", null,
                        new ByteArrayInputStream(new byte[0]));
            }
        });
        web.addJavascriptInterface(new Host(), "host");
        setContentView(web);
        web.loadUrl(HOME + "index.html");
    }

    /** What the page can ask the app to do. */
    private final class Host {
        @JavascriptInterface
        public void quit() {
            runOnUiThread(new Runnable() {
                @Override
                public void run() {
                    finish();
                }
            });
        }
    }

    private static String type(String path) {
        if (path.endsWith(".html")) return "text/html";
        if (path.endsWith(".js")) return "text/javascript";
        if (path.endsWith(".wasm")) return "application/wasm";
        if (path.endsWith(".json")) return "application/json";
        if (path.endsWith(".png")) return "image/png";
        if (path.endsWith(".webp")) return "image/webp";
        if (path.endsWith(".ogg")) return "audio/ogg";
        if (path.endsWith(".ttf")) return "font/ttf";
        if (path.endsWith(".py")) return "text/plain";
        return "application/octet-stream";
    }

    @Override
    public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (focused) {
            web.setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                    | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
        }
    }

    // ---- game controllers: buttons and sticks are passed on by number, the way the game counts them
    private final float[] axes = new float[6];
    private float hatX, hatY;

    private static int button(int code) {
        switch (code) {
            case KeyEvent.KEYCODE_BUTTON_A: return 0;
            case KeyEvent.KEYCODE_BUTTON_B: return 1;
            case KeyEvent.KEYCODE_BUTTON_X: return 2;
            case KeyEvent.KEYCODE_BUTTON_Y: return 3;
            case KeyEvent.KEYCODE_BUTTON_SELECT: return 4;
            case KeyEvent.KEYCODE_BUTTON_START: return 6;
            case KeyEvent.KEYCODE_BUTTON_THUMBL: return 7;
            case KeyEvent.KEYCODE_BUTTON_THUMBR: return 8;
            case KeyEvent.KEYCODE_BUTTON_L1: return 9;
            case KeyEvent.KEYCODE_BUTTON_R1: return 10;
            case KeyEvent.KEYCODE_DPAD_UP: return 11;
            case KeyEvent.KEYCODE_DPAD_DOWN: return 12;
            case KeyEvent.KEYCODE_DPAD_LEFT: return 13;
            case KeyEvent.KEYCODE_DPAD_RIGHT: return 14;
            default: return -1;
        }
    }

    private void tell(String call, int number, String value, InputDevice device) {
        String name = JSONObject.quote(device == null ? "Controller" : device.getName());
        web.evaluateJavascript("window." + call + "&&" + call + "(" + number + "," + value + "," + name + ")", null);
    }

    private static boolean fromPad(int source) {
        return (source & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
                || (source & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK;
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent e) {
        int number = button(e.getKeyCode());
        if (number < 0 || !fromPad(e.getSource())) return super.dispatchKeyEvent(e);
        if (e.getRepeatCount() == 0) {
            tell("padButton", number, String.valueOf(e.getAction() == KeyEvent.ACTION_DOWN), e.getDevice());
        }
        return true;
    }

    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent e) {
        if ((e.getSource() & InputDevice.SOURCE_JOYSTICK) != InputDevice.SOURCE_JOYSTICK) {
            return super.dispatchGenericMotionEvent(e);
        }
        // left stick, right stick, then the two triggers (pads report those under either of two names)
        float[] now = {e.getAxisValue(MotionEvent.AXIS_X), e.getAxisValue(MotionEvent.AXIS_Y),
                e.getAxisValue(MotionEvent.AXIS_Z), e.getAxisValue(MotionEvent.AXIS_RZ),
                Math.max(e.getAxisValue(MotionEvent.AXIS_LTRIGGER), e.getAxisValue(MotionEvent.AXIS_BRAKE)),
                Math.max(e.getAxisValue(MotionEvent.AXIS_RTRIGGER), e.getAxisValue(MotionEvent.AXIS_GAS))};
        for (int i = 0; i < now.length; i++) {
            if (Math.abs(now[i] - axes[i]) > .1f || (now[i] == 0 && axes[i] != 0)) {
                axes[i] = now[i];
                tell("padAxis", i, String.valueOf(now[i]), e.getDevice());
            }
        }
        float x = e.getAxisValue(MotionEvent.AXIS_HAT_X), y = e.getAxisValue(MotionEvent.AXIS_HAT_Y);
        if (x != hatX) {
            if (hatX != 0) tell("padButton", hatX < 0 ? 13 : 14, "false", e.getDevice());
            if (x != 0) tell("padButton", x < 0 ? 13 : 14, "true", e.getDevice());
            hatX = x;
        }
        if (y != hatY) {
            if (hatY != 0) tell("padButton", hatY < 0 ? 11 : 12, "false", e.getDevice());
            if (y != 0) tell("padButton", y < 0 ? 11 : 12, "true", e.getDevice());
            hatY = y;
        }
        return true;
    }

    @Override
    public void onBackPressed() {
        web.evaluateJavascript("window.goBack&&goBack()", null);
    }

    @Override
    protected void onPause() {
        super.onPause();
        web.onPause();
    }

    @Override
    protected void onResume() {
        super.onResume();
        web.onResume();
    }

    @Override
    protected void onDestroy() {
        web.destroy();
        super.onDestroy();
    }
}
