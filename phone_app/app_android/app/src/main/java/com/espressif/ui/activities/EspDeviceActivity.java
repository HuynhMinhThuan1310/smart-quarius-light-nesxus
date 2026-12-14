// Copyright 2020 Espressif Systems (Shanghai) PTE LTD
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

package com.espressif.ui.activities;

import android.animation.AnimatorSet;
import android.animation.ObjectAnimator;
import android.animation.ValueAnimator;
import android.app.TimePickerDialog;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.os.Handler;
import android.speech.RecognizerIntent;
import android.util.Log;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.Menu;
import android.view.MenuItem;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowManager;
import android.view.animation.OvershootInterpolator;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.RelativeLayout;
import android.widget.TextView;
import android.widget.Toast;

import androidx.annotation.Nullable;
import androidx.appcompat.app.AlertDialog;
import androidx.appcompat.app.AppCompatActivity;
import androidx.appcompat.widget.SwitchCompat;
import androidx.core.widget.ContentLoadingProgressBar;
import androidx.recyclerview.widget.LinearLayoutManager;
import androidx.recyclerview.widget.RecyclerView;
import androidx.swiperefreshlayout.widget.SwipeRefreshLayout;

import com.espressif.AppConstants;
import com.espressif.EspApplication;
import com.espressif.NetworkApiManager;
import com.espressif.cloudapi.ApiResponseListener;
import com.espressif.cloudapi.CloudException;
import com.espressif.local_control.EspLocalDevice;
import com.espressif.rainmaker.BuildConfig;
import com.espressif.rainmaker.R;
import org.json.JSONObject;
import java.io.BufferedReader;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import com.espressif.ui.adapters.AttrParamAdapter;
import com.espressif.ui.adapters.ParamAdapter;
import com.espressif.ui.models.Device;
import com.espressif.ui.models.Param;
import com.espressif.ui.models.UpdateEvent;
import com.google.android.material.appbar.MaterialToolbar;
import com.google.android.material.snackbar.Snackbar;
import com.google.gson.JsonObject;
import com.larswerkman.holocolorpicker.ColorPicker;
import com.warkiz.tickseekbar.OnSeekChangeListener;
import com.warkiz.tickseekbar.SeekParams;
import com.warkiz.tickseekbar.TickSeekBar;

import org.greenrobot.eventbus.EventBus;
import org.greenrobot.eventbus.Subscribe;
import org.greenrobot.eventbus.ThreadMode;

import java.text.SimpleDateFormat;
import java.util.ArrayList;
import java.util.Calendar;
import java.util.Date;
import java.util.LinkedList;
import java.util.Locale;

public class EspDeviceActivity extends AppCompatActivity {

    private static final String TAG = EspDeviceActivity.class.getSimpleName();

    private static final int NODE_DETAILS_ACTIVITY_REQUEST = 10;
    private static final int REQ_CODE_VOICE_CONTROL = 202;
    private static final int UPDATE_INTERVAL = 5000;

    private RelativeLayout rlNodeStatus;
    private TextView tvNoParam, tvNodeStatus, tvOnlineBadge;
    private ImageView ivSecureLocal;
    private RecyclerView paramRecyclerView;
    private RecyclerView attrRecyclerView;
    private SwipeRefreshLayout swipeRefreshLayout;
    private Snackbar snackbar;

    private Device device;
    private EspApplication espApp;
    private NetworkApiManager networkApiManager;
    private ParamAdapter paramAdapter;
    private AttrParamAdapter attrAdapter;
    private ArrayList<Param> paramList;
    private ArrayList<Param> attributeList;
    private Handler handler;
    private ContentLoadingProgressBar progressBar;
    private boolean isNodeOnline;
    private long timeStampOfStatus;
    private boolean isNetworkAvailable = true;
    private boolean shouldGetParams = true;
    private RelativeLayout rlProgress, rlParam;

    // Stitch Board 2 Views
    private TextView tvDetailName, tvDetailChipStatus, tvDetailSub;
    private ImageView ivHeroPower;
    private TextView tvHeroPowerStatus, tvHeroPowerSub;
    private TextView tvWheelHex, tvWheelCenterHex;
    private ColorPicker detailColorPicker;
    private FrameLayout flWheelCenter;
    private TickSeekBar sbDetailSaturation;
    private View chipMoodDaylight, chipMoodWarm, chipMoodOcean, chipMoodSunset, chipMoodParty;
    private TextView tvBrightnessPercent;
    private TickSeekBar sbDetailBrightness;
    private TextView tvCctBadge;
    private TickSeekBar sbDetailCct;
    private TextView chipEffectBreath, chipEffectFlash, chipEffectRainbow, chipEffectStatic;
    private SwitchCompat switchDetailTimer, switchEcoMode, switchAquaAutoCycle;
    private TextView tvPmModeBadge, tvSatLabel, tvEcoStatePill, tvAquaLightingToday;
    private TextView chipAquaDaylight, chipAquaPlant, chipAquaSunrise, chipAquaMoonlight;
    private TextView chipAquaFeeding, chipAquaMaintenance, chipAquaAcclimation;
    private TextView chipFxStatic, chipFxShimmer, chipFxCloud, chipFxStorm;
    private TextView chipFxRainbow, chipFxOcean, chipFxSunset, chipFxSparkle;
    private TextView tabCtrlColor, tabCtrlAqua, tabCtrlSchedule, tvAquaModeDesc;
    private View cardColorWheel, cardBrightness, cardAquariumControls;
    private View llAquaModesBlock, llAquaScheduleBlock;
    private View rowAquaDailyTimer;
    private TextView tvAquaTimerSummary, tvAquaTimerBadge;
    private View btnTopBack, btnTopInfo, haloGlow, viewCenterSwatch;
    private View btnHeroVoice, cardEcoPower, cardOptimizationInsights;
    private View cardMenuOta, cardMenuVoice, cardMenuShare;
    private AnimatorSet haloPulseAnimator;
    private boolean isDraggingBrightness = false;

    private Param powerParam, hueParam, brightnessParam, saturationParam, pmModeParam, insightsParam;
    private Param aquaModeParam, lightEffectParam, dailyTimerParam, autoCycleParam, lightingTodayParam;
    private boolean dailyTimerEnabled = false;
    private int dailyTimerOnHour = 7, dailyTimerOnMin = 0;
    private int dailyTimerOffHour = 21, dailyTimerOffMin = 0;
    private final LinkedList<Integer> telemetryHistory = new LinkedList<>();
    private final LinkedList<String> eventLogHistory = new LinkedList<>();

    @Override
    protected void onCreate(Bundle savedInstanceState) {

        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_esp_device);

        espApp = (EspApplication) getApplicationContext();
        networkApiManager = new NetworkApiManager(getApplicationContext());
        device = getIntent().getParcelableExtra(AppConstants.KEY_ESP_DEVICE);
        handler = new Handler();
        isNodeOnline = espApp.nodeMap.get(device.getNodeId()).isOnline();
        timeStampOfStatus = espApp.nodeMap.get(device.getNodeId()).getTimeStampOfStatus();
        snackbar = Snackbar.make(findViewById(R.id.params_parent_layout), R.string.msg_no_internet, Snackbar.LENGTH_INDEFINITE);
        ArrayList<Param> espDeviceParams = device.getParams();
        setParamList(espDeviceParams);

        initViews();
        updateUi();
    }

    @Override
    protected void onStart() {
        super.onStart();
        if (!EventBus.getDefault().isRegistered(this)) {
            EventBus.getDefault().register(this);
        }
    }

    @Override
    protected void onStop() {
        if (EventBus.getDefault().isRegistered(this)) {
            EventBus.getDefault().unregister(this);
        }
        super.onStop();
    }

    @Subscribe(threadMode = ThreadMode.MAIN)
    public void onEvent(UpdateEvent event) {
        if (event != null && event.getEventType() == AppConstants.UpdateEventType.EVENT_LOCAL_DEVICE_UPDATE) {
            Log.d(TAG, "Local device updated via mDNS -> syncing UI immediately");
            updateUi();
            if (!shouldGetParams) {
                startUpdateValueTask();
            }
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (powerParam != null && powerParam.getSwitchStatus()) { startHaloPulse(); }
        if (!espApp.localDeviceMap.containsKey(device.getNodeId())) {
            espApp.startLocalDeviceDiscovery();
        }
        getNodeDetails();
    }

    @Override
    protected void onPause() {
        super.onPause();
        stopUpdateValueTask();
    }

    @Override
    protected void onDestroy() {
        stopHaloPulse();
        stopUpdateValueTask();
        super.onDestroy();
    }

    @Override
    public boolean onCreateOptionsMenu(Menu menu) {
        super.onCreateOptionsMenu(menu);
        menu.add(Menu.NONE, 1, Menu.NONE, R.string.btn_info).setIcon(R.drawable.ic_node_info).setShowAsAction(MenuItem.SHOW_AS_ACTION_ALWAYS);
        return true;
    }

    @Override
    public boolean onOptionsItemSelected(MenuItem item) {

        switch (item.getItemId()) {

            case 1:
                goToNodeDetailsActivity();
                return true;

            default:
                return super.onOptionsItemSelected(item);
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, @Nullable Intent data) {
        super.onActivityResult(requestCode, resultCode, data);

        if (requestCode == NODE_DETAILS_ACTIVITY_REQUEST && resultCode == RESULT_OK) {
            finish();
        } else if (requestCode == REQ_CODE_VOICE_CONTROL && resultCode == RESULT_OK && data != null) {
            ArrayList<String> results = data.getStringArrayListExtra(RecognizerIntent.EXTRA_RESULTS);
            if (results != null && !results.isEmpty()) {
                handleSpokenVoiceCommand(results.get(0));
            }
        }
    }

    public void updateDeviceNameInTitle(String deviceName) {
        getSupportActionBar().setTitle(deviceName);
    }

    public boolean isNodeOnline() {
        return isNodeOnline;
    }

    public void startUpdateValueTask() {
        shouldGetParams = true;
        handler.removeCallbacks(updateValuesTask);
        handler.postDelayed(updateValuesTask, UPDATE_INTERVAL);
    }

    public void stopUpdateValueTask() {
        shouldGetParams = false;
        handler.removeCallbacks(updateValuesTask);
    }

    private void goToNodeDetailsActivity() {
        Intent intent = new Intent(EspDeviceActivity.this, NodeDetailsActivity.class);
        intent.putExtra(AppConstants.KEY_NODE_ID, device.getNodeId());
        startActivityForResult(intent, NODE_DETAILS_ACTIVITY_REQUEST);
    }

    private Runnable updateValuesTask = new Runnable() {

        @Override
        public void run() {
            if (shouldGetParams) {
                getValues();
            }
        }
    };

    private void initViews() {

        MaterialToolbar toolbar = findViewById(R.id.toolbar);
        setSupportActionBar(toolbar);
        getSupportActionBar().setDisplayHomeAsUpEnabled(true);
        getSupportActionBar().setDisplayShowHomeEnabled(true);
        toolbar.setNavigationIcon(R.drawable.ic_arrow_left);
        toolbar.setNavigationOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                finish();
            }
        });

        tvNoParam = findViewById(R.id.tv_no_params);
        progressBar = findViewById(R.id.progress_get_params);

        rlParam = findViewById(R.id.params_parent_layout);
        rlProgress = findViewById(R.id.rl_progress);

        rlNodeStatus = findViewById(R.id.rl_node_status);
        tvNodeStatus = findViewById(R.id.tv_device_status);
        tvOnlineBadge = findViewById(R.id.tv_online_badge);
        ivSecureLocal = findViewById(R.id.iv_secure_local);

        getSupportActionBar().setTitle(device.getUserVisibleName());

        paramRecyclerView = findViewById(R.id.rv_dynamic_param_list);
        attrRecyclerView = findViewById(R.id.rv_static_param_list);
        swipeRefreshLayout = findViewById(R.id.swipe_container);

        LinearLayoutManager linearLayoutManager = new LinearLayoutManager(getApplicationContext());
        linearLayoutManager.setOrientation(RecyclerView.VERTICAL);
        paramRecyclerView.setLayoutManager(linearLayoutManager);

        LinearLayoutManager linearLayoutManager1 = new LinearLayoutManager(getApplicationContext());
        linearLayoutManager1.setOrientation(RecyclerView.VERTICAL);
        attrRecyclerView.setLayoutManager(linearLayoutManager1);

        paramAdapter = new ParamAdapter(this, device, paramList);
        paramRecyclerView.setAdapter(paramAdapter);

        attrAdapter = new AttrParamAdapter(this, device.getNodeId(), device.getDeviceName(), attributeList);
        attrRecyclerView.setAdapter(attrAdapter);

        swipeRefreshLayout.setOnRefreshListener(new SwipeRefreshLayout.OnRefreshListener() {

            @Override
            public void onRefresh() {
                getNodeDetails();
            }
        });

        initStitchControls();
    }

    private void initStitchControls() {
        tvDetailName = findViewById(R.id.tv_detail_name);
        tvDetailChipStatus = findViewById(R.id.tv_detail_chip_status);
        tvDetailSub = findViewById(R.id.tv_detail_sub);

        ivHeroPower = findViewById(R.id.iv_hero_power);
        tvHeroPowerStatus = findViewById(R.id.tv_hero_power_status);
        tvHeroPowerSub = findViewById(R.id.tv_hero_power_sub);

        tvWheelHex = findViewById(R.id.tv_wheel_hex);
        detailColorPicker = findViewById(R.id.detail_color_picker);
        flWheelCenter = findViewById(R.id.fl_wheel_center);
        tvWheelCenterHex = findViewById(R.id.tv_wheel_center_hex);
        sbDetailSaturation = findViewById(R.id.sb_detail_saturation);

        chipMoodDaylight = findViewById(R.id.chip_mood_daylight);
        chipMoodWarm = findViewById(R.id.chip_mood_warm);
        chipMoodOcean = findViewById(R.id.chip_mood_ocean);
        chipMoodSunset = findViewById(R.id.chip_mood_sunset);
        chipMoodParty = findViewById(R.id.chip_mood_party);

        tvBrightnessPercent = findViewById(R.id.tv_brightness_percent);
        sbDetailBrightness = findViewById(R.id.sb_detail_brightness);

        tvCctBadge = findViewById(R.id.tv_cct_badge);
        sbDetailCct = findViewById(R.id.sb_detail_cct);

        chipEffectBreath = findViewById(R.id.chip_effect_breath);
        chipEffectFlash = findViewById(R.id.chip_effect_flash);
        chipEffectRainbow = findViewById(R.id.chip_effect_rainbow);
        chipEffectStatic = findViewById(R.id.chip_effect_static);

        switchDetailTimer = findViewById(R.id.switch_detail_timer);
        switchEcoMode = findViewById(R.id.switch_eco_mode);
        switchAquaAutoCycle = findViewById(R.id.switch_aqua_auto_cycle);
        tvPmModeBadge = findViewById(R.id.tv_pm_mode_badge);
        tvEcoStatePill = findViewById(R.id.tv_eco_state_pill);
        tvSatLabel = findViewById(R.id.tv_sat_label);
        tvAquaLightingToday = findViewById(R.id.tv_aqua_lighting_today);

        chipAquaDaylight = findViewById(R.id.chip_aqua_daylight);
        chipAquaPlant = findViewById(R.id.chip_aqua_plant);
        chipAquaSunrise = findViewById(R.id.chip_aqua_sunrise);
        chipAquaMoonlight = findViewById(R.id.chip_aqua_moonlight);
        chipAquaFeeding = findViewById(R.id.chip_aqua_feeding);
        chipAquaMaintenance = findViewById(R.id.chip_aqua_maintenance);
        chipAquaAcclimation = findViewById(R.id.chip_aqua_acclimation);

        chipFxStatic = findViewById(R.id.chip_fx_static);
        chipFxShimmer = findViewById(R.id.chip_fx_shimmer);
        chipFxCloud = findViewById(R.id.chip_fx_cloud);
        chipFxStorm = findViewById(R.id.chip_fx_storm);
        chipFxRainbow = findViewById(R.id.chip_fx_rainbow);
        chipFxOcean = findViewById(R.id.chip_fx_ocean);
        chipFxSunset = findViewById(R.id.chip_fx_sunset);
        chipFxSparkle = findViewById(R.id.chip_fx_sparkle);

        rowAquaDailyTimer = findViewById(R.id.row_aqua_daily_timer);
        tvAquaTimerSummary = findViewById(R.id.tv_aqua_timer_summary);
        tvAquaTimerBadge = findViewById(R.id.tv_aqua_timer_badge);

        tabCtrlColor = findViewById(R.id.tab_ctrl_color);
        tabCtrlAqua = findViewById(R.id.tab_ctrl_aqua);
        tabCtrlSchedule = findViewById(R.id.tab_ctrl_schedule);
        tvAquaModeDesc = findViewById(R.id.tv_aqua_mode_desc);
        cardColorWheel = findViewById(R.id.card_color_wheel);
        cardBrightness = findViewById(R.id.card_brightness);
        cardAquariumControls = findViewById(R.id.card_aquarium_controls);
        llAquaModesBlock = findViewById(R.id.ll_aqua_modes_block);
        llAquaScheduleBlock = findViewById(R.id.ll_aqua_schedule_block);

        setupAquariumControls();
        setupDeviceControlTabs();
        btnTopBack = findViewById(R.id.btn_top_back);
        btnTopInfo = findViewById(R.id.btn_top_info);
        haloGlow = findViewById(R.id.halo_glow);
        viewCenterSwatch = findViewById(R.id.view_center_swatch);
        btnHeroVoice = findViewById(R.id.btn_hero_voice);
        cardEcoPower = findViewById(R.id.card_eco_power);
        cardOptimizationInsights = findViewById(R.id.card_optimization_insights);
        cardMenuOta = findViewById(R.id.card_menu_ota);
        cardMenuVoice = findViewById(R.id.card_menu_voice);
        cardMenuShare = findViewById(R.id.card_menu_share);

        if (btnTopBack != null) {
            btnTopBack.setOnClickListener(v -> finish());
        }
        if (btnTopInfo != null) {
            btnTopInfo.setOnClickListener(v -> goToNodeDetailsActivity());
        }

        if (ivHeroPower != null) {
            ivHeroPower.setOnClickListener(new View.OnClickListener() {
                @Override
                public void onClick(View v) {
                    animateTapPop(v);
                    boolean nextStatus = !(powerParam != null && powerParam.getSwitchStatus());
                    if (powerParam != null) {
                        powerParam.setSwitchStatus(nextStatus);
                    }
                    stopUpdateValueTask();
                    updateUi();
                    sendParamUpdate(powerParam != null ? powerParam.getName() : "Power", nextStatus);
                }
            });
        }

        if (detailColorPicker != null) {
            detailColorPicker.setShowOldCenterColor(false);
            detailColorPicker.setOnColorSelectedListener(new ColorPicker.OnColorSelectedListener() {
                @Override
                public void onColorSelected(int color) {
                    float[] hsv = new float[3];
                    Color.colorToHSV(color, hsv);
                    int hue = Math.round(hsv[0]);
                    // Always keep Saturation at 100% so RGB colors stay pure and accurate
                    int pureRgb = Color.HSVToColor(new float[]{hue, 1.0f, 1.0f});
                    String hex = String.format("#%06X", (0xFFFFFF & pureRgb));
                    if (tvWheelHex != null) tvWheelHex.setText(hex);
                    updateCenterSwatchColor(pureRgb);
                    // Clear preset Aquarium Mode highlight immediately when user picks a custom RGB color
                    highlightAquariumChip(null);
                    if (aquaModeParam != null) aquaModeParam.setLabelValue("Custom");
                    recordInsightsEvent("Đổi màu RGB → " + hex + " (Hue " + hue + "°)");

                    JsonObject jsonParam = new JsonObject();
                    jsonParam.addProperty("Hue", hue);
                    jsonParam.addProperty("Saturation", 100);
                    JsonObject body = new JsonObject();
                    body.add(device.getDeviceName(), jsonParam);
                    networkApiManager.updateParamValue(device.getNodeId(), body, new ApiResponseListener() {
                        @Override public void onSuccess(Bundle data) { startUpdateValueTask(); }
                        @Override public void onResponseFailure(Exception exception) {}
                        @Override public void onNetworkFailure(Exception exception) {}
                    });
                }
            });
        }

        if (sbDetailSaturation != null) {
            sbDetailSaturation.setOnSeekChangeListener(new OnSeekChangeListener() {
                @Override
                public void onSeeking(SeekParams seekParams) {
                    if (tvSatLabel != null) {
                        tvSatLabel.setText(seekParams.progress + "%");
                    }
                }
                @Override
                public void onStartTrackingTouch(TickSeekBar tickSeekBar) {}
                @Override
                public void onStopTrackingTouch(TickSeekBar tickSeekBar) {
                    sendParamUpdate("Saturation", tickSeekBar.getProgress());
                }
            });
        }

        if (chipMoodDaylight != null) {
            chipMoodDaylight.setOnClickListener(v -> {
                highlightMoodChip(chipMoodDaylight);
                sendMoodPreset(200, 15, "Daylight");
            });
        }
        if (chipMoodWarm != null) {
            chipMoodWarm.setOnClickListener(v -> {
                highlightMoodChip(chipMoodWarm);
                sendMoodPreset(40, 80, "Warm White");
            });
        }
        if (chipMoodOcean != null) {
            chipMoodOcean.setOnClickListener(v -> {
                highlightMoodChip(chipMoodOcean);
                sendMoodPreset(195, 100, "Ocean Blue");
            });
        }
        if (chipMoodSunset != null) {
            chipMoodSunset.setOnClickListener(v -> {
                highlightMoodChip(chipMoodSunset);
                sendMoodPreset(18, 90, "Sunset");
            });
        }
        if (chipMoodParty != null) {
            chipMoodParty.setOnClickListener(v -> {
                highlightMoodChip(chipMoodParty);
                sendMoodPreset(295, 100, "Neon Party");
            });
        }

        if (sbDetailBrightness != null) {
            sbDetailBrightness.setOnSeekChangeListener(new OnSeekChangeListener() {
                @Override
                public void onSeeking(SeekParams seekParams) {
                    if (tvBrightnessPercent != null) {
                        tvBrightnessPercent.setText(seekParams.progress + "%");
                    }
                }
                @Override
                public void onStartTrackingTouch(TickSeekBar tickSeekBar) {
                    isDraggingBrightness = true;
                    stopUpdateValueTask();
                }
                @Override
                public void onStopTrackingTouch(TickSeekBar tickSeekBar) {
                    isDraggingBrightness = false;
                    int progress = tickSeekBar.getProgress();
                    if (brightnessParam != null) {
                        brightnessParam.setValue(progress);
                    }
                    sendParamUpdate("Brightness", progress);
                }
            });
        }

        if (sbDetailCct != null) {
            sbDetailCct.setOnSeekChangeListener(new OnSeekChangeListener() {
                @Override
                public void onSeeking(SeekParams seekParams) {
                    if (tvCctBadge != null) {
                        int p = seekParams.progress;
                        int kelvin = 2700 + (p * 38);
                        kelvin = (kelvin / 50) * 50;
                        String label = "Trung tính";
                        if (kelvin < 3500) label = "Ấm dịu";
                        else if (kelvin > 5300) label = "Lạnh sáng";
                        tvCctBadge.setText(kelvin + "K • " + label);
                    }
                }
                @Override public void onStartTrackingTouch(TickSeekBar tickSeekBar) {}
                @Override public void onStopTrackingTouch(TickSeekBar tickSeekBar) {
                    sendParamUpdate("CCT", tickSeekBar.getProgress());
                }
            });
        }

        View.OnClickListener effectListener = new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                TextView[] effects = new TextView[]{chipEffectBreath, chipEffectFlash, chipEffectRainbow, chipEffectStatic};
                for (TextView tv : effects) {
                    if (tv == null) continue;
                    if (tv == v) {
                        tv.setBackgroundResource(R.drawable.bg_effect_pill_active);
                        tv.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.colorPrimary));
                    } else {
                        tv.setBackgroundResource(R.drawable.bg_preset_chip_inactive);
                        tv.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.color_dark_gray));
                    }
                }
                if (v instanceof TextView) {
                    Toast.makeText(EspDeviceActivity.this, "Đã bật hiệu ứng: " + ((TextView) v).getText(), Toast.LENGTH_SHORT).show();
                }
            }
        };
        if (chipEffectBreath != null) chipEffectBreath.setOnClickListener(effectListener);
        if (chipEffectFlash != null) chipEffectFlash.setOnClickListener(effectListener);
        if (chipEffectRainbow != null) chipEffectRainbow.setOnClickListener(effectListener);
        if (chipEffectStatic != null) chipEffectStatic.setOnClickListener(effectListener);

        if (switchDetailTimer != null) {
            switchDetailTimer.setOnCheckedChangeListener((buttonView, isChecked) -> {
                Toast.makeText(EspDeviceActivity.this, isChecked ? "Đã hẹn giờ tắt đèn sau 45 phút" : "Đã hủy hẹn giờ tắt", Toast.LENGTH_SHORT).show();
            });
        }

        if (switchEcoMode != null) {
            switchEcoMode.setOnCheckedChangeListener((buttonView, isChecked) -> {
                if (!buttonView.isPressed()) return;
                if (tvPmModeBadge != null) {
                    tvPmModeBadge.setText(isChecked ? "Đang bật • Light Sleep (10MHz)" : "Hiệu năng cao • 80MHz");
                    tvPmModeBadge.setTextColor(Color.parseColor(isChecked ? "#34D399" : "#94A3B8"));
                }
                recordInsightsEvent(isChecked ? "Bật Eco Mode (Light Sleep 10MHz)" : "Bật Performance Mode (80MHz)");
                Toast.makeText(EspDeviceActivity.this,
                        isChecked ? "🍃 Đã bật Tiết kiệm năng lượng (Light Sleep)" : "⚡ Đã bật Hiệu năng cao (80MHz)",
                        Toast.LENGTH_SHORT).show();
            });
        }

        if (cardOptimizationInsights != null) {
            cardOptimizationInsights.setOnClickListener(v -> showInsightsDashboardDialog());
        }

        View.OnClickListener voiceClickListener = v -> startGoogleVoiceRecording();

        View.OnLongClickListener voiceLongClickListener = v -> {
            Intent intent = new Intent(EspDeviceActivity.this, VoiceServicesActivity.class);
            startActivity(intent);
            return true;
        };

        if (btnHeroVoice != null) {
            btnHeroVoice.setOnClickListener(voiceClickListener);
            btnHeroVoice.setOnLongClickListener(voiceLongClickListener);
        }
        if (cardMenuVoice != null) {
            cardMenuVoice.setOnClickListener(voiceClickListener);
            cardMenuVoice.setOnLongClickListener(voiceLongClickListener);
        }

        if (cardMenuOta != null) {
            cardMenuOta.setOnClickListener(v -> showLiveOtaUpdateDialog());
        }
        if (cardMenuShare != null) {
            cardMenuShare.setOnClickListener(v -> goToNodeDetailsActivity());
        }
    }

    private void setupAquariumControls() {
        if (chipAquaDaylight != null) chipAquaDaylight.setOnClickListener(v -> selectAquariumMode("Daylight", chipAquaDaylight));
        if (chipAquaPlant != null) chipAquaPlant.setOnClickListener(v -> selectAquariumMode("Plant Growth", chipAquaPlant));
        if (chipAquaSunrise != null) chipAquaSunrise.setOnClickListener(v -> selectAquariumMode("Sunrise/Sunset", chipAquaSunrise));
        if (chipAquaMoonlight != null) chipAquaMoonlight.setOnClickListener(v -> selectAquariumMode("Moonlight", chipAquaMoonlight));
        if (chipAquaFeeding != null) chipAquaFeeding.setOnClickListener(v -> selectAquariumMode("Feeding", chipAquaFeeding));
        if (chipAquaMaintenance != null) chipAquaMaintenance.setOnClickListener(v -> selectAquariumMode("Maintenance", chipAquaMaintenance));
        if (chipAquaAcclimation != null) chipAquaAcclimation.setOnClickListener(v -> selectAquariumMode("Acclimation", chipAquaAcclimation));

        if (chipFxStatic != null) chipFxStatic.setOnClickListener(v -> selectLightEffect("Static", chipFxStatic));
        if (chipFxShimmer != null) chipFxShimmer.setOnClickListener(v -> selectLightEffect("Water Shimmer", chipFxShimmer));
        if (chipFxCloud != null) chipFxCloud.setOnClickListener(v -> selectLightEffect("Cloud Passing", chipFxCloud));
        if (chipFxStorm != null) chipFxStorm.setOnClickListener(v -> selectLightEffect("Thunderstorm", chipFxStorm));
        if (chipFxRainbow != null) chipFxRainbow.setOnClickListener(v -> selectLightEffect("Rainbow Flow", chipFxRainbow));
        if (chipFxOcean != null) chipFxOcean.setOnClickListener(v -> selectLightEffect("Ocean Wave", chipFxOcean));
        if (chipFxSunset != null) chipFxSunset.setOnClickListener(v -> selectLightEffect("Sunset Glow", chipFxSunset));
        if (chipFxSparkle != null) chipFxSparkle.setOnClickListener(v -> selectLightEffect("Starlight Sparkle", chipFxSparkle));

        if (rowAquaDailyTimer != null) {
            rowAquaDailyTimer.setOnClickListener(v -> showDailyTimerDialog());
        }

        if (switchAquaAutoCycle != null) {
            switchAquaAutoCycle.setOnCheckedChangeListener((buttonView, isChecked) -> {
                if (!buttonView.isPressed()) return;
                sendParamUpdate("Auto 24h Cycle", isChecked);
                Toast.makeText(EspDeviceActivity.this,
                        isChecked ? "🌅 Đã bật Chu kỳ Mặt trời 24h tự động" : "Đã tắt Chu kỳ 24h tự động",
                        Toast.LENGTH_SHORT).show();
            });
        }
    }

    private void setupDeviceControlTabs() {
        if (tabCtrlColor != null) tabCtrlColor.setOnClickListener(v -> { animateTapPop(v); selectDeviceTab(0); });
        if (tabCtrlAqua != null) tabCtrlAqua.setOnClickListener(v -> { animateTapPop(v); selectDeviceTab(1); });
        if (tabCtrlSchedule != null) tabCtrlSchedule.setOnClickListener(v -> { animateTapPop(v); selectDeviceTab(2); });
        selectDeviceTab(0);
    }

    private void selectDeviceTab(int tabIndex) {
        TextView[] tabs = new TextView[]{tabCtrlColor, tabCtrlAqua, tabCtrlSchedule};
        int cActive = androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.colorPrimary);
        int cInactive = androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.color_dark_gray);
        for (int i = 0; i < tabs.length; i++) {
            if (tabs[i] == null) continue;
            if (i == tabIndex) {
                tabs[i].setBackgroundResource(R.drawable.bg_preset_chip_active);
                tabs[i].setTextColor(cActive);
            } else {
                tabs[i].setBackgroundResource(R.drawable.bg_preset_chip_inactive);
                tabs[i].setTextColor(cInactive);
            }
        }
        if (cardColorWheel != null) cardColorWheel.setVisibility(tabIndex == 0 ? View.VISIBLE : View.GONE);
        if (cardBrightness != null) cardBrightness.setVisibility(tabIndex == 0 ? View.VISIBLE : View.GONE);
        if (cardAquariumControls != null) cardAquariumControls.setVisibility((tabIndex == 1 || tabIndex == 2) ? View.VISIBLE : View.GONE);
        if (llAquaModesBlock != null) llAquaModesBlock.setVisibility(tabIndex == 1 ? View.VISIBLE : View.GONE);
        if (llAquaScheduleBlock != null) llAquaScheduleBlock.setVisibility(tabIndex == 2 ? View.VISIBLE : View.GONE);
        if (cardEcoPower != null) cardEcoPower.setVisibility(tabIndex == 2 ? View.VISIBLE : View.GONE);
    }

    private void updateAquariumModeDescription(String modeName) {
        if (tvAquaModeDesc == null || modeName == null) return;
        String desc;
        switch (modeName) {
            case "Plant Growth":
                desc = "🌿 Thủy sinh: Phổ xanh–đỏ kích thích cây quang hợp tốt và lên màu rực rỡ.";
                break;
            case "Sunrise/Sunset":
                desc = "🌅 Bình minh/Hoàng hôn: Ánh vàng cam dịu nhẹ, giúp cá không bị giật mình.";
                break;
            case "Moonlight":
                desc = "🌙 Ánh trăng: Xanh lam dịu buổi tối, ngắm cá đẹp mà không gây rêu hại.";
                break;
            case "Feeding":
                desc = "🐟 Cho ăn: Ánh sáng ấm thu hút cá ngoi lên mặt nước, tạo thói quen ăn đúng giờ.";
                break;
            case "Maintenance":
                desc = "🔧 Vệ sinh: Sáng trắng 100% giúp nhìn rõ cặn bẩn khi cắt tỉa và thay nước.";
                break;
            case "Acclimation":
                desc = "💧 Thích nghi: Giảm sáng dịu (~35%) cho cá/cây mới thả đỡ bị sốc môi trường.";
                break;
            default:
                desc = "☀️ Ánh sáng ngày: Trắng sáng tự nhiên, ngắm cá rõ nét ban ngày.";
                break;
        }
        tvAquaModeDesc.setText(desc);
    }

    private void selectAquariumMode(String modeName, TextView activeChip) {
        animateTapPop(activeChip);
        highlightAquariumChip(activeChip);
        updateAquariumModeDescription(modeName);
        if (aquaModeParam != null) {
            aquaModeParam.setLabelValue(modeName);
        }
        stopUpdateValueTask();
        sendParamUpdate("Aquarium Mode", modeName);
    }

    private void highlightAquariumChip(TextView activeChip) {
        TextView[] chips = new TextView[]{
                chipAquaDaylight, chipAquaPlant, chipAquaSunrise,
                chipAquaMoonlight, chipAquaFeeding, chipAquaMaintenance, chipAquaAcclimation
        };
        for (TextView chip : chips) {
            if (chip == null) continue;
            if (chip == activeChip) {
                chip.setBackgroundResource(R.drawable.bg_preset_chip_active);
                chip.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.colorPrimary));
            } else {
                chip.setBackgroundResource(R.drawable.bg_preset_chip_inactive);
                chip.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.color_dark_gray));
            }
        }
    }

    private void syncAquariumModeChip(String modeName) {
        if (modeName == null) return;
        updateAquariumModeDescription(modeName);
        switch (modeName) {
            case "Daylight": highlightAquariumChip(chipAquaDaylight); break;
            case "Plant Growth": highlightAquariumChip(chipAquaPlant); break;
            case "Sunrise/Sunset": highlightAquariumChip(chipAquaSunrise); break;
            case "Moonlight": highlightAquariumChip(chipAquaMoonlight); break;
            case "Feeding": highlightAquariumChip(chipAquaFeeding); break;
            case "Maintenance": highlightAquariumChip(chipAquaMaintenance); break;
            case "Acclimation": highlightAquariumChip(chipAquaAcclimation); break;
            default: highlightAquariumChip(null); break;
        }
    }

    private void selectLightEffect(String effectName, TextView activeChip) {
        animateTapPop(activeChip);
        highlightEffectChip(activeChip);
        if (lightEffectParam != null) {
            lightEffectParam.setLabelValue(effectName);
        }
        stopUpdateValueTask();
        sendParamUpdate("Light Effect", effectName);
    }

    private void highlightEffectChip(TextView activeChip) {
        TextView[] chips = new TextView[]{
                chipFxStatic, chipFxShimmer, chipFxCloud, chipFxStorm,
                chipFxRainbow, chipFxOcean, chipFxSunset, chipFxSparkle
        };
        for (TextView chip : chips) {
            if (chip == null) continue;
            if (chip == activeChip) {
                chip.setBackgroundResource(R.drawable.bg_preset_chip_active);
                chip.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.colorPrimary));
            } else {
                chip.setBackgroundResource(R.drawable.bg_preset_chip_inactive);
                chip.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.color_dark_gray));
            }
        }
    }

    private void syncLightEffectChip(String effectName) {
        if (effectName == null) return;
        switch (effectName) {
            case "Water Shimmer": highlightEffectChip(chipFxShimmer); break;
            case "Cloud Passing": highlightEffectChip(chipFxCloud); break;
            case "Thunderstorm": highlightEffectChip(chipFxStorm); break;
            case "Rainbow Flow": highlightEffectChip(chipFxRainbow); break;
            case "Ocean Wave": highlightEffectChip(chipFxOcean); break;
            case "Sunset Glow": highlightEffectChip(chipFxSunset); break;
            case "Starlight Sparkle": highlightEffectChip(chipFxSparkle); break;
            default: highlightEffectChip(chipFxStatic); break;
        }
    }

    private void syncDailyTimerUi(String timerStr) {
        if (timerStr != null && timerStr.contains("|")) {
            String[] parts = timerStr.split("\\|");
            if (parts.length == 3) {
                dailyTimerEnabled = "ON".equalsIgnoreCase(parts[0]);
                String[] onParts = parts[1].split(":");
                String[] offParts = parts[2].split(":");
                try {
                    if (onParts.length == 2) {
                        dailyTimerOnHour = Integer.parseInt(onParts[0]);
                        dailyTimerOnMin = Integer.parseInt(onParts[1]);
                    }
                    if (offParts.length == 2) {
                        dailyTimerOffHour = Integer.parseInt(offParts[0]);
                        dailyTimerOffMin = Integer.parseInt(offParts[1]);
                    }
                } catch (NumberFormatException ignored) {}
            }
        }
        String onText = String.format(Locale.US, "%02d:%02d", dailyTimerOnHour, dailyTimerOnMin);
        String offText = String.format(Locale.US, "%02d:%02d", dailyTimerOffHour, dailyTimerOffMin);
        if (tvAquaTimerSummary != null) {
            if (dailyTimerEnabled) {
                tvAquaTimerSummary.setText("Bật " + onText + " • Tắt " + offText + " (Lặp mỗi ngày)");
                tvAquaTimerSummary.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.color_text_on));
            } else {
                tvAquaTimerSummary.setText("Đang tắt (" + onText + " – " + offText + ") • Chạm để cài giờ");
                tvAquaTimerSummary.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.color_text_secondary));
            }
        }
        if (tvAquaTimerBadge != null) {
            if (dailyTimerEnabled) {
                tvAquaTimerBadge.setText("ĐANG BẬT");
                tvAquaTimerBadge.setBackgroundResource(R.drawable.bg_effect_pill_active);
                tvAquaTimerBadge.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.color_text_on));
            } else {
                tvAquaTimerBadge.setText("CÀI GIỜ");
                tvAquaTimerBadge.setBackgroundResource(R.drawable.bg_preset_chip_inactive);
                tvAquaTimerBadge.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.colorPrimary));
            }
        }
    }

    private void showDailyTimerDialog() {
        final boolean[] selEnabled = {dailyTimerEnabled};
        final int[] selOnH = {dailyTimerOnHour};
        final int[] selOnM = {dailyTimerOnMin};
        final int[] selOffH = {dailyTimerOffHour};
        final int[] selOffM = {dailyTimerOffMin};

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        int pad = dpToPx(18);
        root.setPadding(pad, dpToPx(12), pad, dpToPx(8));

        // Toggle row
        LinearLayout toggleRow = new LinearLayout(this);
        toggleRow.setOrientation(LinearLayout.HORIZONTAL);
        toggleRow.setGravity(Gravity.CENTER_VERTICAL);
        TextView tvEn = new TextView(this);
        tvEn.setLayoutParams(new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        tvEn.setText("Bật hẹn giờ hàng ngày");
        tvEn.setTextSize(14);
        tvEn.setTypeface(null, Typeface.BOLD);
        tvEn.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.color_text));
        SwitchCompat swEn = new SwitchCompat(this);
        swEn.setChecked(selEnabled[0]);
        swEn.setOnCheckedChangeListener((b, checked) -> selEnabled[0] = checked);
        toggleRow.addView(tvEn);
        toggleRow.addView(swEn);
        root.addView(toggleRow);

        // ON time picker row
        LinearLayout onRow = new LinearLayout(this);
        onRow.setOrientation(LinearLayout.HORIZONTAL);
        onRow.setGravity(Gravity.CENTER_VERTICAL);
        onRow.setPadding(0, dpToPx(14), 0, dpToPx(6));
        TextView tvOnLabel = new TextView(this);
        tvOnLabel.setLayoutParams(new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        tvOnLabel.setText("☀️ Giờ tự động BẬT:");
        tvOnLabel.setTextSize(13);
        tvOnLabel.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.color_dark_gray));
        TextView tvOnPick = new TextView(this);
        tvOnPick.setText(String.format(Locale.US, "%02d:%02d", selOnH[0], selOnM[0]));
        tvOnPick.setTextSize(15);
        tvOnPick.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        tvOnPick.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.colorPrimary));
        tvOnPick.setBackgroundResource(R.drawable.bg_voice_circle_cyan);
        tvOnPick.setPadding(dpToPx(14), dpToPx(7), dpToPx(14), dpToPx(7));
        tvOnPick.setOnClickListener(v -> new TimePickerDialog(this, (view, hourOfDay, minute) -> {
            selOnH[0] = hourOfDay;
            selOnM[0] = minute;
            tvOnPick.setText(String.format(Locale.US, "%02d:%02d", hourOfDay, minute));
            swEn.setChecked(true);
            selEnabled[0] = true;
        }, selOnH[0], selOnM[0], true).show());
        onRow.addView(tvOnLabel);
        onRow.addView(tvOnPick);
        root.addView(onRow);

        // OFF time picker row
        LinearLayout offRow = new LinearLayout(this);
        offRow.setOrientation(LinearLayout.HORIZONTAL);
        offRow.setGravity(Gravity.CENTER_VERTICAL);
        offRow.setPadding(0, dpToPx(8), 0, dpToPx(12));
        TextView tvOffLabel = new TextView(this);
        tvOffLabel.setLayoutParams(new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        tvOffLabel.setText("🌙 Giờ tự động TẮT:");
        tvOffLabel.setTextSize(13);
        tvOffLabel.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.color_dark_gray));
        TextView tvOffPick = new TextView(this);
        tvOffPick.setText(String.format(Locale.US, "%02d:%02d", selOffH[0], selOffM[0]));
        tvOffPick.setTextSize(15);
        tvOffPick.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        tvOffPick.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.colorPrimary));
        tvOffPick.setBackgroundResource(R.drawable.bg_voice_circle_cyan);
        tvOffPick.setPadding(dpToPx(14), dpToPx(7), dpToPx(14), dpToPx(7));
        tvOffPick.setOnClickListener(v -> new TimePickerDialog(this, (view, hourOfDay, minute) -> {
            selOffH[0] = hourOfDay;
            selOffM[0] = minute;
            tvOffPick.setText(String.format(Locale.US, "%02d:%02d", hourOfDay, minute));
            swEn.setChecked(true);
            selEnabled[0] = true;
        }, selOffH[0], selOffM[0], true).show());
        offRow.addView(tvOffLabel);
        offRow.addView(tvOffPick);
        root.addView(offRow);

        TextView tvNote = new TextView(this);
        tvNote.setText("Lịch chạy trực tiếp trên ESP32-C3 (múi giờ VN). Đèn tự bật/tắt đúng giờ ngay cả khi tắt điện thoại.");
        tvNote.setTextSize(11);
        tvNote.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.color_text_secondary));
        root.addView(tvNote);

        new AlertDialog.Builder(this)
                .setTitle("⏰ Hẹn giờ • " + device.getUserVisibleName())
                .setView(root)
                .setPositiveButton("Lưu hẹn giờ", (dialog, which) -> {
                    String payload = String.format(Locale.US, "%s|%02d:%02d|%02d:%02d",
                            selEnabled[0] ? "ON" : "OFF", selOnH[0], selOnM[0], selOffH[0], selOffM[0]);
                    syncDailyTimerUi(payload);
                    sendParamUpdate("Daily Timer", payload);
                    Toast.makeText(this,
                            selEnabled[0] ? "⏰ Đã lưu lịch: Bật " + String.format(Locale.US, "%02d:%02d", selOnH[0], selOnM[0])
                                    + " • Tắt " + String.format(Locale.US, "%02d:%02d", selOffH[0], selOffM[0])
                                    : "Đã tắt hẹn giờ hàng ngày",
                            Toast.LENGTH_SHORT).show();
                })
                .setNegativeButton("Hủy", null)
                .show();
    }

    private void startGoogleVoiceRecording() {
        Intent intent = new Intent(RecognizerIntent.ACTION_RECOGNIZE_SPEECH);
        intent.putExtra(RecognizerIntent.EXTRA_LANGUAGE_MODEL, RecognizerIntent.LANGUAGE_MODEL_FREE_FORM);
        intent.putExtra(RecognizerIntent.EXTRA_LANGUAGE, "vi-VN");
        intent.putExtra(RecognizerIntent.EXTRA_PROMPT, "Google Assistant • Nói lệnh điều khiển đèn (VD: Bật đèn, Tắt đèn, Màu xanh, Độ sáng 80%)...");
        try {
            startActivityForResult(intent, REQ_CODE_VOICE_CONTROL);
        } catch (ActivityNotFoundException e) {
            showFallbackVoiceDialog();
        }
    }

    private void showFallbackVoiceDialog() {
        String[] commands = new String[]{
                "🎙️ \"Bật đèn phòng khách\"",
                "🎙️ \"Chế độ đọc sách (Ấm 70%)\"",
                "🎙️ \"Màu xanh Ocean Blue\"",
                "🎙️ \"Bật chế độ tiết kiệm điện\"",
                "🎙️ \"Tắt đèn\"",
                "🔗 Cài đặt Google Home & Amazon Alexa"
        };
        new AlertDialog.Builder(EspDeviceActivity.this)
                .setTitle("🎙️ Google Assistant • Đang nghe...")
                .setItems(commands, (dialog, which) -> {
                    if (which == 0) handleSpokenVoiceCommand("Bật đèn");
                    else if (which == 1) handleSpokenVoiceCommand("Chế độ đọc sách");
                    else if (which == 2) handleSpokenVoiceCommand("Màu xanh Ocean Blue");
                    else if (which == 3) handleSpokenVoiceCommand("Bật tiết kiệm điện");
                    else if (which == 4) handleSpokenVoiceCommand("Tắt đèn");
                    else if (which == 5) {
                        Intent intent = new Intent(EspDeviceActivity.this, VoiceServicesActivity.class);
                        startActivity(intent);
                    }
                })
                .show();
    }

    private void handleSpokenVoiceCommand(String spokenText) {
        String lower = spokenText.toLowerCase();
        Toast.makeText(this, "🎙️ Google Assistant: \"" + spokenText + "\"", Toast.LENGTH_SHORT).show();

        if (lower.contains("tắt") || lower.contains("off")) {
            sendParamUpdate(powerParam != null ? powerParam.getName() : "Power", false);
        } else if (lower.contains("thủy sinh") || lower.contains("plant")) {
            selectAquariumMode("Plant Growth", chipAquaPlant);
        } else if (lower.contains("bình minh") || lower.contains("hoàng hôn") || lower.contains("sunrise")) {
            selectAquariumMode("Sunrise/Sunset", chipAquaSunrise);
        } else if (lower.contains("ánh trăng") || lower.contains("trăng") || lower.contains("moon")) {
            selectAquariumMode("Moonlight", chipAquaMoonlight);
        } else if (lower.contains("cho ăn") || lower.contains("feed")) {
            selectAquariumMode("Feeding", chipAquaFeeding);
        } else if (lower.contains("vệ sinh") || lower.contains("bảo dưỡng")) {
            selectAquariumMode("Maintenance", chipAquaMaintenance);
        } else if (lower.contains("thích nghi")) {
            selectAquariumMode("Acclimation", chipAquaAcclimation);
        } else if (lower.contains("cầu vồng") || lower.contains("rainbow")) {
            selectLightEffect("Rainbow Flow", chipFxRainbow);
        } else if (lower.contains("đại dương") || lower.contains("ocean")) {
            selectLightEffect("Ocean Wave", chipFxOcean);
        } else if (lower.contains("hiệu ứng hoàng hôn") || lower.contains("sunset glow")) {
            selectLightEffect("Sunset Glow", chipFxSunset);
        } else if (lower.contains("lấp lánh") || lower.contains("ánh sao") || lower.contains("sparkle") || lower.contains("starlight")) {
            selectLightEffect("Starlight Sparkle", chipFxSparkle);
        } else if (lower.contains("sóng nước") || lower.contains("sóng") || lower.contains("shimmer")) {
            selectLightEffect("Water Shimmer", chipFxShimmer);
        } else if (lower.contains("mây trôi") || lower.contains("mây") || lower.contains("cloud")) {
            selectLightEffect("Cloud Passing", chipFxCloud);
        } else if (lower.contains("mưa") || lower.contains("giông") || lower.contains("sấm") || lower.contains("storm")) {
            selectLightEffect("Thunderstorm", chipFxStorm);
        } else if (lower.contains("tĩnh") || lower.contains("static")) {
            selectLightEffect("Static", chipFxStatic);
        } else if (lower.contains("24") || lower.contains("chu kỳ")) {
            boolean turnOn = !lower.contains("tắt");
            if (switchAquaAutoCycle != null) switchAquaAutoCycle.setChecked(turnOn);
            sendParamUpdate("Auto 24h Cycle", turnOn);
        } else if (lower.contains("tiết kiệm") || lower.contains("eco") || lower.contains("sleep")) {
            if (switchEcoMode != null) {
                switchEcoMode.setChecked(true);
                if (tvPmModeBadge != null) {
                    tvPmModeBadge.setText("Đang bật • Light Sleep (10MHz)");
                    tvPmModeBadge.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.color_text_on));
                }
            }
        } else if (lower.contains("đọc sách") || lower.contains("ấm") || lower.contains("vàng") || lower.contains("warm")) {
            highlightMoodChip(chipMoodWarm);
            sendMoodPreset(40, 80, "Warm White");
        } else if (lower.contains("xanh") || lower.contains("ocean") || lower.contains("blue")) {
            highlightMoodChip(chipMoodOcean);
            sendMoodPreset(195, 100, "Ocean Blue");
        } else if (lower.contains("cam") || lower.contains("đỏ") || lower.contains("sunset") || lower.contains("red")) {
            highlightMoodChip(chipMoodSunset);
            sendMoodPreset(18, 90, "Sunset");
        } else if (lower.contains("tím") || lower.contains("hồng") || lower.contains("party")) {
            highlightMoodChip(chipMoodParty);
            sendMoodPreset(295, 100, "Neon Party");
        } else if (lower.contains("trắng") || lower.contains("daylight")) {
            highlightMoodChip(chipMoodDaylight);
            sendMoodPreset(200, 15, "Daylight");
        } else if (lower.contains("sáng") || lower.contains("%") || lower.contains("phần trăm")) {
            int num = 80;
            String digits = lower.replaceAll("[^0-9]", "");
            if (!digits.isEmpty()) {
                try {
                    num = Math.max(1, Math.min(100, Integer.parseInt(digits)));
                } catch (NumberFormatException ignored) {}
            } else if (lower.contains("tối đa") || lower.contains("hết cỡ")) {
                num = 100;
            } else if (lower.contains("nhỏ") || lower.contains("yếu")) {
                num = 25;
            }
            if (sbDetailBrightness != null) sbDetailBrightness.setProgress(num);
            if (tvBrightnessPercent != null) tvBrightnessPercent.setText(num + "%");
            sendParamUpdate("Brightness", num);
        } else {
            sendParamUpdate(powerParam != null ? powerParam.getName() : "Power", true);
        }
    }

    private void highlightMoodChip(View activeChip) {
        View[] chips = new View[]{chipMoodDaylight, chipMoodWarm, chipMoodOcean, chipMoodSunset, chipMoodParty};
        for (View chip : chips) {
            if (chip == null) continue;
            chip.setBackgroundResource(chip == activeChip ? R.drawable.bg_preset_chip_active : R.drawable.bg_preset_chip_inactive);
        }
    }

    private void updateCenterSwatchColor(int color) {
        if (viewCenterSwatch != null && viewCenterSwatch.getBackground() instanceof GradientDrawable) {
            GradientDrawable gd = (GradientDrawable) viewCenterSwatch.getBackground().mutate();
            gd.setColor(color);
        }
    }

    private void sendMoodPreset(int hue, int sat, String name) {
        float[] hsv = new float[]{hue, sat / 100.0f, 1.0f};
        int rgb = Color.HSVToColor(hsv);
        if (detailColorPicker != null) detailColorPicker.setColor(rgb);
        String hex = String.format("#%06X", (0xFFFFFF & rgb));
        if (tvWheelHex != null) tvWheelHex.setText(hex);
        updateCenterSwatchColor(rgb);
        recordInsightsEvent("Chọn Preset: " + name + " (" + hex + ")");
        Toast.makeText(this, "Đã chọn: " + name, Toast.LENGTH_SHORT).show();

        JsonObject jsonParam = new JsonObject();
        jsonParam.addProperty("Hue", hue);
        jsonParam.addProperty("Saturation", sat);
        JsonObject body = new JsonObject();
        body.add(device.getDeviceName(), jsonParam);
        networkApiManager.updateParamValue(device.getNodeId(), body, new ApiResponseListener() {
            @Override public void onSuccess(Bundle data) { startUpdateValueTask(); }
            @Override public void onResponseFailure(Exception exception) {}
            @Override public void onNetworkFailure(Exception exception) {}
        });
    }

    public void sendParamUpdate(String paramName, Object value) {
        recordInsightsEvent(paramName + " → " + value);
        if (paramName.equalsIgnoreCase("Brightness") && value instanceof Number) {
            pushTelemetrySample(((Number) value).intValue());
        } else if (paramName.equalsIgnoreCase("Power") && value instanceof Boolean) {
            boolean on = (Boolean) value;
            int b = sbDetailBrightness != null ? sbDetailBrightness.getProgress() : 80;
            pushTelemetrySample(on ? b : 0);
        }
        showParamUpdateLoading("Đang cập nhật...");
        JsonObject jsonParam = new JsonObject();
        if (value instanceof Boolean) {
            jsonParam.addProperty(paramName, (Boolean) value);
        } else if (value instanceof Number) {
            jsonParam.addProperty(paramName, (Number) value);
        } else {
            jsonParam.addProperty(paramName, value.toString());
        }
        JsonObject body = new JsonObject();
        body.add(device.getDeviceName(), jsonParam);

        networkApiManager.updateParamValue(device.getNodeId(), body, new ApiResponseListener() {
            @Override
            public void onSuccess(Bundle data) {
                runOnUiThread(() -> {
                    hideParamUpdateLoading();
                    startUpdateValueTask();
                });
            }

            @Override
            public void onResponseFailure(Exception exception) {
                runOnUiThread(() -> {
                    hideParamUpdateLoading();
                    startUpdateValueTask();
                    Toast.makeText(EspDeviceActivity.this, "Cập nhật thông số thất bại", Toast.LENGTH_SHORT).show();
                });
            }

            @Override
            public void onNetworkFailure(Exception exception) {
                runOnUiThread(() -> {
                    hideParamUpdateLoading();
                    startUpdateValueTask();
                    Toast.makeText(EspDeviceActivity.this, R.string.msg_no_internet, Toast.LENGTH_SHORT).show();
                });
            }
        });
    }

    private void getNodeDetails() {

        stopUpdateValueTask();

        networkApiManager.getNodeDetails(device.getNodeId(), new ApiResponseListener() {

            @Override
            public void onSuccess(Bundle data) {

                runOnUiThread(new Runnable() {

                    @Override
                    public void run() {

                        isNetworkAvailable = true;
                        hideLoading();
                        snackbar.dismiss();
                        swipeRefreshLayout.setRefreshing(false);
                        updateUi();
                        startUpdateValueTask();
                    }
                });
            }

            @Override
            public void onResponseFailure(Exception exception) {
                runOnUiThread(() -> {
                    isNetworkAvailable = true;
                    hideLoading();
                    snackbar.dismiss();
                    swipeRefreshLayout.setRefreshing(false);
                    updateUi();
                    startUpdateValueTask();
                });
            }

            @Override
            public void onNetworkFailure(Exception exception) {
                runOnUiThread(() -> {
                    hideLoading();
                    swipeRefreshLayout.setRefreshing(false);
                    updateUi();
                    startUpdateValueTask();
                });
            }
        });
    }

    private void getValues() {

        networkApiManager.getParamsValues(device.getNodeId(), new ApiResponseListener() {

            @Override
            public void onSuccess(Bundle data) {

                runOnUiThread(new Runnable() {

                    @Override
                    public void run() {
                        isNetworkAvailable = true;
                        hideLoading();
                        swipeRefreshLayout.setRefreshing(false);
                        updateUi();
                        if (shouldGetParams) {
                            handler.removeCallbacks(updateValuesTask);
                            handler.postDelayed(updateValuesTask, UPDATE_INTERVAL);
                        }
                    }
                });
            }

            @Override
            public void onResponseFailure(Exception exception) {
                runOnUiThread(() -> {
                    isNetworkAvailable = true;
                    hideLoading();
                    swipeRefreshLayout.setRefreshing(false);
                    updateUi();
                    if (shouldGetParams) {
                        handler.removeCallbacks(updateValuesTask);
                        handler.postDelayed(updateValuesTask, UPDATE_INTERVAL);
                    }
                });
            }

            @Override
            public void onNetworkFailure(Exception exception) {
                runOnUiThread(() -> {
                    hideLoading();
                    swipeRefreshLayout.setRefreshing(false);
                    updateUi();
                    if (shouldGetParams) {
                        handler.removeCallbacks(updateValuesTask);
                        handler.postDelayed(updateValuesTask, UPDATE_INTERVAL);
                    }
                });
            }
        });
    }

    private void setParamList(ArrayList<Param> paramArrayList) {

        if (paramList == null || attributeList == null) {

            paramList = new ArrayList<>();
            attributeList = new ArrayList<>();
        }

        for (int i = 0; i < paramArrayList.size(); i++) {

            Param updatedParam = paramArrayList.get(i);
            boolean isFound = false;

            if (updatedParam.isDynamicParam()) {

                String pName = updatedParam.getName() != null ? updatedParam.getName().toLowerCase() : "";
                String pType = updatedParam.getParamType() != null ? updatedParam.getParamType().toLowerCase() : "";
                if (pName.contains("power") || pName.contains("hue") || pName.contains("bright") || pName.contains("saturat") || pName.contains("name") || pName.contains("insight")
                        || pName.contains("aquarium") || pName.contains("auto 24h") || pName.contains("lighting today") || pName.contains("light effect") || pName.contains("daily timer")
                        || pType.contains("power") || pType.contains("hue") || pType.contains("bright") || pType.contains("saturat") || pType.contains("name")) {
                    // Handled by Stitch custom cards above.
                    continue;
                }

                for (int j = 0; j < paramList.size(); j++) {

                    if (paramList.get(j).getName() != null && paramList.get(j).getName().equals(updatedParam.getName())) {

                        isFound = true;
                        paramList.set(j, updatedParam);
                        break;
                    }
                }

                if (!isFound) {
                    paramList.add(updatedParam);
                }

            } else {

                for (int j = 0; j < attributeList.size(); j++) {

                    if (attributeList.get(j).getName() != null && attributeList.get(j).getName().equals(updatedParam.getName())) {

                        isFound = true;
                        attributeList.set(j, updatedParam);
                        break;
                    }
                }

                if (!isFound) {
                    attributeList.add(updatedParam);
                }
            }
        }
    }

    private void updateUi() {

        boolean deviceFound = false;
        if (espApp.nodeMap.containsKey(device.getNodeId())) {

            ArrayList<Device> devices = espApp.nodeMap.get(device.getNodeId()).getDevices();
            isNodeOnline = espApp.nodeMap.get(device.getNodeId()).isOnline();
            timeStampOfStatus = espApp.nodeMap.get(device.getNodeId()).getTimeStampOfStatus();

            for (int i = 0; i < devices.size(); i++) {

                if (device.getDeviceName().equals(devices.get(i).getDeviceName())) {

                    device = devices.get(i);
                    deviceFound = true;
                    break;
                }
            }

        } else {
            Log.e(TAG, "Node does not exist in list. It may be deleted.");
            finish();
            return;
        }

        if (!deviceFound) {
            Log.e(TAG, "Device does not exist in node.");
            finish();
            return;
        }

        ArrayList<Param> espDeviceParams = device.getParams();
        setParamList(espDeviceParams);

        rlNodeStatus.setVisibility(View.VISIBLE);
        if (!isNodeOnline) {

            if (tvOnlineBadge != null) {
                tvOnlineBadge.setText("NGOẠI TUYẾN");
                tvOnlineBadge.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.alert));
            }

            if (espApp.localDeviceMap.containsKey(device.getNodeId())) {

                EspLocalDevice localDevice = espApp.localDeviceMap.get(device.getNodeId());
                if (localDevice.getSecurityType() == 1) {
                    ivSecureLocal.setVisibility(View.VISIBLE);
                } else {
                    ivSecureLocal.setVisibility(View.GONE);
                }
                tvNodeStatus.setText(R.string.local_device_text);

            } else {
                ivSecureLocal.setVisibility(View.GONE);
                String offlineText = getString(R.string.status_offline);
                tvNodeStatus.setText(offlineText);

                if (timeStampOfStatus != 0) {

                    Calendar calendar = Calendar.getInstance();
                    int day = calendar.get(Calendar.DATE);

                    calendar.setTimeInMillis(timeStampOfStatus);
                    int offlineDay = calendar.get(Calendar.DATE);

                    if (day == offlineDay) {

                        SimpleDateFormat formatter = new SimpleDateFormat("HH:mm");
                        String time = formatter.format(calendar.getTime());
                        offlineText = getString(R.string.offline_at) + " " + time;

                    } else {

                        SimpleDateFormat formatter = new SimpleDateFormat("dd/MM/yy, HH:mm");
                        String time = formatter.format(calendar.getTime());
                        offlineText = getString(R.string.offline_at) + " " + time;
                    }
                    tvNodeStatus.setText(offlineText);
                }
            }

        } else {

            if (tvOnlineBadge != null) {
                tvOnlineBadge.setText("TRỰC TUYẾN • LAN");
                tvOnlineBadge.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.color_text_on));
            }
            if (espApp.localDeviceMap.containsKey(device.getNodeId())) {

                EspLocalDevice localDevice = espApp.localDeviceMap.get(device.getNodeId());
                if (localDevice.getSecurityType() == 1) {
                    ivSecureLocal.setVisibility(View.VISIBLE);
                } else {
                    ivSecureLocal.setVisibility(View.GONE);
                }
                tvNodeStatus.setText(R.string.local_device_text);
            } else {
                ivSecureLocal.setVisibility(View.VISIBLE);
                tvNodeStatus.setText("ESP32-C3 • Sảnh chính");
            }
        }

        // Stitch Board 2 Controls Binding
        for (Param p : espDeviceParams) {
            if (p == null) continue;
            String name = p.getName() != null ? p.getName().toLowerCase() : "";
            String paramType = p.getParamType() != null ? p.getParamType().toLowerCase() : "";
            if (name.equals("power mode")) {
                pmModeParam = p;
            } else if (name.equals("esp insights")) {
                insightsParam = p;
            } else if (name.equals("aquarium mode")) {
                aquaModeParam = p;
            } else if (name.equals("light effect")) {
                lightEffectParam = p;
            } else if (name.equals("daily timer")) {
                dailyTimerParam = p;
            } else if (name.equals("auto 24h cycle")) {
                autoCycleParam = p;
            } else if (name.equals("lighting today")) {
                lightingTodayParam = p;
            } else if (name.contains("power") || paramType.contains("power")) {
                powerParam = p;
            } else if (name.contains("hue") || paramType.contains("hue")) {
                hueParam = p;
            } else if (name.contains("bright") || paramType.contains("bright")) {
                brightnessParam = p;
            } else if (name.contains("saturat") || paramType.contains("saturat")) {
                saturationParam = p;
            }
        }

        if (tvDetailName != null) {
            tvDetailName.setText(device.getUserVisibleName());
        }
        if (tvDetailChipStatus != null) {
            tvDetailChipStatus.setText(isNodeOnline ? "● ĐÃ KẾT NỐI" : "○ NGOẠI TUYẾN");
            tvDetailChipStatus.setTextColor(getResources().getColor(isNodeOnline ? R.color.colorAccent : R.color.alert));
        }
        if (tvDetailSub != null) {
            tvDetailSub.setText("ESP32-C3 • Sảnh chính • Cập nhật trực tiếp");
        }

        // Power Hero Button + Auto Power Management Status
        if (ivHeroPower != null) {
            boolean isOn = powerParam != null && powerParam.getSwitchStatus();
            if (isOn) {
                ivHeroPower.setBackgroundResource(R.drawable.bg_hero_power_on);
                ivHeroPower.setImageResource(R.drawable.ic_switch_on);
                startHaloPulse();
                if (tvHeroPowerStatus != null) {
                    tvHeroPowerStatus.setText("ĐANG BẬT");
                    tvHeroPowerStatus.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.colorPrimary));
                }
                if (tvHeroPowerSub != null) {
                    int curB = brightnessParam != null ? (int) brightnessParam.getValue() : 85;
                    double watts = Math.max(0.5, (curB / 100.0) * 9.0);
                    tvHeroPowerSub.setText(String.format(Locale.US, "%.1fW • 5V WS2812B • Độ sáng: %d%%", watts, curB));
                }
                if (tvPmModeBadge != null) {
                    tvPmModeBadge.setText("Hiệu năng cao • 80MHz (Đèn bật)");
                    tvPmModeBadge.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.color_text_secondary));
                }
                if (tvEcoStatePill != null) {
                    tvEcoStatePill.setText("80 MHz");
                    tvEcoStatePill.setBackgroundResource(R.drawable.bg_preset_chip_inactive);
                    tvEcoStatePill.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.color_dark_gray));
                }
            } else {
                ivHeroPower.setBackgroundResource(R.drawable.bg_hero_power_off);
                ivHeroPower.setImageResource(R.drawable.ic_switch_off);
                stopHaloPulse();
                if (tvHeroPowerStatus != null) {
                    tvHeroPowerStatus.setText("ĐÃ TẮT");
                    tvHeroPowerStatus.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.color_text_secondary));
                }
                if (tvHeroPowerSub != null) {
                    tvHeroPowerSub.setText("Chế độ chờ: 0.2W • Light Sleep");
                }
                if (tvPmModeBadge != null) {
                    tvPmModeBadge.setText("Đang tiết kiệm điện • Light Sleep");
                    tvPmModeBadge.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.color_text_on));
                }
                if (tvEcoStatePill != null) {
                    tvEcoStatePill.setText("ECO ON");
                    tvEcoStatePill.setBackgroundResource(R.drawable.bg_effect_pill_active);
                    tvEcoStatePill.setTextColor(androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.color_text_on));
                }
            }
        }

        // Smart Aquarium Mode, Light Effect, Auto 24h Cycle & Daily Photoperiod Sync
        if (aquaModeParam != null && aquaModeParam.getLabelValue() != null) {
            syncAquariumModeChip(aquaModeParam.getLabelValue());
        }
        if (lightEffectParam != null && lightEffectParam.getLabelValue() != null) {
            syncLightEffectChip(lightEffectParam.getLabelValue());
        }
        if (dailyTimerParam != null && dailyTimerParam.getLabelValue() != null) {
            syncDailyTimerUi(dailyTimerParam.getLabelValue());
        }
        if (autoCycleParam != null && switchAquaAutoCycle != null) {
            switchAquaAutoCycle.setChecked(autoCycleParam.getSwitchStatus());
        }
        if (lightingTodayParam != null && lightingTodayParam.getLabelValue() != null && tvAquaLightingToday != null) {
            tvAquaLightingToday.setText("☀️ " + lightingTodayParam.getLabelValue());
        }

        // Brightness Seek
        if (brightnessParam != null && sbDetailBrightness != null && !isDraggingBrightness) {
            int bVal = (int) brightnessParam.getValue();
            sbDetailBrightness.setProgress(bVal);
            if (tvBrightnessPercent != null) {
                tvBrightnessPercent.setText(bVal + "%");
            }
            boolean isOn = powerParam != null && powerParam.getSwitchStatus();
            pushTelemetrySample(isOn ? bVal : 0);
        }

        // Hue & Saturation
        if (hueParam != null && detailColorPicker != null) {
            int hVal = (int) hueParam.getValue();
            int sVal = saturationParam != null ? (int) saturationParam.getValue() : 100;
            float[] hsv = new float[]{hVal, sVal / 100.0f, 1.0f};
            int rgb = Color.HSVToColor(hsv);
            detailColorPicker.setColor(rgb);
            String hex = String.format("#%06X", (0xFFFFFF & rgb));
            if (tvWheelHex != null) tvWheelHex.setText(hex);
            updateCenterSwatchColor(rgb);
        }
        if (saturationParam != null && sbDetailSaturation != null) {
            int sVal = (int) saturationParam.getValue();
            sbDetailSaturation.setProgress(sVal);
            if (tvSatLabel != null) {
                tvSatLabel.setText(sVal + "%");
            }
        }

        getSupportActionBar().setTitle("Chi tiết Thiết bị");

        paramAdapter.updateList(paramList);
        paramAdapter.notifyDataSetChanged();

        attrAdapter.updateList(attributeList);
        attrAdapter.notifyDataSetChanged();

        tvNoParam.setVisibility(View.GONE);
        if (paramList.size() <= 0 && attributeList.size() <= 0) {
            paramRecyclerView.setVisibility(View.GONE);
            attrRecyclerView.setVisibility(View.GONE);
        } else {
            paramRecyclerView.setVisibility(View.VISIBLE);
            attrRecyclerView.setVisibility(View.VISIBLE);
        }

        getSupportActionBar().setTitle("Chi tiết Thiết bị");

        if (!isNetworkAvailable) {
            if (!snackbar.isShown()) {
                snackbar = Snackbar.make(findViewById(R.id.params_parent_layout), R.string.msg_no_internet, Snackbar.LENGTH_INDEFINITE);
            }
            snackbar.show();
        }
    }

    private void pushTelemetrySample(int val) {
        int clamped = Math.max(0, Math.min(100, val));
        if (telemetryHistory.isEmpty()) {
            // Seed initial baseline points so chart always has a smooth curve
            int[] seed = new int[]{45, 50, 60, 60, 75, 70, clamped};
            for (int s : seed) telemetryHistory.add(s);
        } else {
            telemetryHistory.add(clamped);
            while (telemetryHistory.size() > 12) {
                telemetryHistory.removeFirst();
            }
        }
    }

    private void recordInsightsEvent(String desc) {
        String ts = new SimpleDateFormat("HH:mm:ss", Locale.getDefault()).format(new Date());
        eventLogHistory.addFirst("[" + ts + "] " + desc);
        while (eventLogHistory.size() > 6) {
            eventLogHistory.removeLast();
        }
    }

    private int dpToPx(int dp) {
        return Math.round(TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, dp, getResources().getDisplayMetrics()));
    }

    private GradientDrawable makeInsightCardBg(int fillColor, int strokeColor, int radiusDp) {
        GradientDrawable gd = new GradientDrawable();
        gd.setShape(GradientDrawable.RECTANGLE);
        gd.setColor(fillColor);
        gd.setStroke(dpToPx(1), strokeColor);
        gd.setCornerRadius(dpToPx(radiusDp));
        return gd;
    }

    /* ==================== User-Approved Live OTA Update (ESP RainMaker Cloud REST API) ==================== */
    private String performOtaHttpRequest(String method, String urlStr, String token, String jsonBody) throws Exception {
        URL url = new URL(urlStr);
        HttpURLConnection conn = (HttpURLConnection) url.openConnection();
        conn.setRequestMethod(method);
        conn.setConnectTimeout(10000);
        conn.setReadTimeout(12000);
        conn.setRequestProperty("Authorization", token);
        conn.setRequestProperty("Accept", "application/json");
        if (jsonBody != null) {
            conn.setRequestProperty("Content-Type", "application/json");
            conn.setDoOutput(true);
            try (OutputStream os = conn.getOutputStream()) {
                os.write(jsonBody.getBytes(StandardCharsets.UTF_8));
            }
        }
        int code = conn.getResponseCode();
        InputStream is = (code >= 200 && code < 300) ? conn.getInputStream() : conn.getErrorStream();
        StringBuilder sb = new StringBuilder();
        if (is != null) {
            try (BufferedReader br = new BufferedReader(new InputStreamReader(is, StandardCharsets.UTF_8))) {
                String line;
                while ((line = br.readLine()) != null) sb.append(line);
            }
        }
        conn.disconnect();
        if (code < 200 || code >= 300) {
            throw new Exception("HTTP " + code + ": " + sb.toString());
        }
        return sb.toString();
    }

    private void showLiveOtaUpdateDialog() {
        final String nodeId = device.getNodeId();
        String currentFw = "v1.1";
        if (espApp.nodeMap.containsKey(nodeId) && espApp.nodeMap.get(nodeId).getFwVersion() != null) {
            currentFw = espApp.nodeMap.get(nodeId).getFwVersion();
            if (!currentFw.startsWith("v") && !currentFw.startsWith("V")) currentFw = "v" + currentFw;
        }
        final String curFwFinal = currentFw;
        final String accessToken = getSharedPreferences(AppConstants.ESP_PREFERENCES, MODE_PRIVATE)
                .getString(AppConstants.KEY_ACCESS_TOKEN, "");
        final String baseApi = BuildConfig.BASE_URL + "/" + AppConstants.CURRENT_VERSION;

        int cText = androidx.core.content.ContextCompat.getColor(this, R.color.color_text);
        int cSub = androidx.core.content.ContextCompat.getColor(this, R.color.color_text_secondary);
        int cPrimary = androidx.core.content.ContextCompat.getColor(this, R.color.colorPrimary);
        int cCardBg = androidx.core.content.ContextCompat.getColor(this, R.color.surface_container_low);
        int cBorder = androidx.core.content.ContextCompat.getColor(this, R.color.color_border);

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(dpToPx(16), dpToPx(12), dpToPx(16), dpToPx(8));

        TextView tvCurrent = new TextView(this);
        tvCurrent.setText("Phiên bản hiện tại: " + curFwFinal + "  •  Dual OTA (ota_0 / ota_1)");
        tvCurrent.setTextSize(12);
        tvCurrent.setTextColor(cSub);
        root.addView(tvCurrent);

        TextView tvStatus = new TextView(this);
        tvStatus.setText("⏳ Đang kiểm tra bản cập nhật từ ESP RainMaker Cloud...");
        tvStatus.setTextSize(13.5f);
        tvStatus.setTypeface(null, Typeface.BOLD);
        tvStatus.setTextColor(cText);
        tvStatus.setBackground(makeInsightCardBg(cCardBg, cBorder, 12));
        tvStatus.setPadding(dpToPx(12), dpToPx(12), dpToPx(12), dpToPx(12));
        LinearLayout.LayoutParams sp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        sp.topMargin = dpToPx(10);
        tvStatus.setLayoutParams(sp);
        root.addView(tvStatus);

        TextView tvDetail = new TextView(this);
        tvDetail.setText("Kiểm tra API: /v1/user/nodes/ota_update");
        tvDetail.setTextSize(11);
        tvDetail.setTextColor(cSub);
        tvDetail.setPadding(dpToPx(2), dpToPx(8), dpToPx(2), 0);
        root.addView(tvDetail);

        LinearLayout progressWrap = new LinearLayout(this);
        progressWrap.setOrientation(LinearLayout.VERTICAL);
        progressWrap.setPadding(0, dpToPx(10), 0, 0);
        progressWrap.setVisibility(View.GONE);

        LinearLayout progressHeader = new LinearLayout(this);
        progressHeader.setOrientation(LinearLayout.HORIZONTAL);
        TextView tvProgLabel = new TextView(this);
        tvProgLabel.setText("Tiến trình cập nhật");
        tvProgLabel.setTextSize(11);
        tvProgLabel.setTextColor(cSub);
        tvProgLabel.setLayoutParams(new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        TextView tvProgPct = new TextView(this);
        tvProgPct.setText("0%");
        tvProgPct.setTextSize(12);
        tvProgPct.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        tvProgPct.setTextColor(cPrimary);
        progressHeader.addView(tvProgLabel);
        progressHeader.addView(tvProgPct);
        progressWrap.addView(progressHeader);

        android.widget.ProgressBar pbOta = new android.widget.ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        pbOta.setMax(100);
        pbOta.setProgress(0);
        LinearLayout.LayoutParams pbp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, dpToPx(8));
        pbp.topMargin = dpToPx(4);
        pbOta.setLayoutParams(pbp);
        progressWrap.addView(pbOta);
        root.addView(progressWrap);

        final int[] otaPct = {0};

        final Handler otaHandler = new Handler(android.os.Looper.getMainLooper());
        final boolean[] dialogAlive = {true};
        final String[] pendingJobId = {null};
        final String[] pendingNewVer = {null};

        AlertDialog dialog = new AlertDialog.Builder(this)
                .setTitle("Cập nhật Firmware (OTA)")
                .setView(root)
                .setPositiveButton("Cập nhật ngay", null)
                .setNeutralButton("Kiểm tra lại", null)
                .setNegativeButton("Đóng", (d, w) -> dialogAlive[0] = false)
                .create();
        dialog.setOnDismissListener(d -> dialogAlive[0] = false);
        dialog.show();

        final android.widget.Button btnUpdate = dialog.getButton(AlertDialog.BUTTON_POSITIVE);
        final android.widget.Button btnRecheck = dialog.getButton(AlertDialog.BUTTON_NEUTRAL);
        btnUpdate.setVisibility(View.GONE);

        final Runnable[] pollStatusTask = new Runnable[1];
        pollStatusTask[0] = () -> {
            if (!dialogAlive[0]) return;
            new Thread(() -> {
                try {
                    String jobParam = (pendingJobId[0] != null && !pendingJobId[0].isEmpty()) ? ("&ota_job_id=" + pendingJobId[0]) : "";
                    String resp = performOtaHttpRequest("GET", baseApi + "/user/nodes/ota_status?node_id=" + nodeId + jobParam, accessToken, null);
                    JSONObject obj = new JSONObject(resp);
                    String st = obj.optString("status", "").toLowerCase();
                    String info = obj.optString("additional_info", "");
                    otaHandler.post(() -> {
                        if (!dialogAlive[0]) return;
                        if (st.contains("success")) {
                            espApp.localDeviceMap.remove(nodeId);
                            String targetVer = (pendingNewVer[0] != null && !pendingNewVer[0].isEmpty()) ? pendingNewVer[0] : "bản mới";
                            String targetClean = targetVer.replaceFirst("^[vV]", "").trim();
                            otaPct[0] = Math.max(otaPct[0], 92);
                            progressWrap.setVisibility(View.VISIBLE);
                            pbOta.setProgress(otaPct[0]);
                            tvProgPct.setText(otaPct[0] + "%");
                            tvStatus.setText("🔄 Đang khởi động lại sang " + targetVer + "... (" + otaPct[0] + "%)");
                            tvStatus.setTextColor(cPrimary);
                            tvDetail.setText("Đã tải xong firmware. Đang chờ đèn khởi động vào " + targetVer + " và kết nối lại Cloud (~15–20 giây)...");
                            final int[] bootAttempt = {0};
                            final Runnable[] verifyBootTask = new Runnable[1];
                            verifyBootTask[0] = () -> {
                                if (!dialogAlive[0]) return;
                                new Thread(() -> {
                                    try {
                                        String cfgResp = performOtaHttpRequest("GET", baseApi + "/user/nodes/config?nodeid=" + nodeId, accessToken, null);
                                        JSONObject cfgObj = new JSONObject(cfgResp);
                                        JSONObject infoObj = cfgObj.optJSONObject("info");
                                        String cloudFw = infoObj != null ? infoObj.optString("fw_version", "").trim() : "";
                                        boolean matched = !targetClean.isEmpty() && cloudFw.equalsIgnoreCase(targetClean);
                                        otaHandler.post(() -> {
                                            if (!dialogAlive[0]) return;
                                            if (matched) {
                                                otaPct[0] = 100;
                                                pbOta.setProgress(100);
                                                tvProgPct.setText("100%");
                                                tvProgPct.setTextColor(Color.parseColor("#10B981"));
                                                tvCurrent.setText("Phiên bản hiện tại: " + targetVer + "  •  Dual OTA (ota_0 / ota_1)");
                                                if (espApp.nodeMap.containsKey(nodeId)) {
                                                    espApp.nodeMap.get(nodeId).setFwVersion(cloudFw);
                                                }
                                                tvStatus.setText("✅ Cập nhật thành công lên " + targetVer + "! (100%)");
                                                tvStatus.setTextColor(Color.parseColor("#10B981"));
                                                tvDetail.setText("Đèn đã chuyển sang " + targetVer + ", nháy Xanh ngọc xác nhận và sẵn sàng điều khiển ngay bây giờ.");
                                                btnRecheck.setEnabled(true);
                                                getNodeDetails();
                                            } else if (bootAttempt[0] < 18) {
                                                bootAttempt[0]++;
                                                otaPct[0] = Math.min(98, Math.max(otaPct[0], 92 + bootAttempt[0] / 3));
                                                pbOta.setProgress(otaPct[0]);
                                                tvProgPct.setText(otaPct[0] + "%");
                                                tvStatus.setText("🔄 Đang khởi động lại sang " + targetVer + "... (" + otaPct[0] + "%)");
                                                otaHandler.postDelayed(verifyBootTask[0], 3000);
                                            } else {
                                                tvStatus.setText("⚠️ Đã tải xong " + targetVer + ", đang chờ đồng bộ");
                                                tvStatus.setTextColor(Color.parseColor("#F59E0B"));
                                                tvDetail.setText("Thiết bị đang hoàn tất khởi động lại. Bấm \"Kiểm tra lại\" sau vài giây.");
                                                btnRecheck.setEnabled(true);
                                            }
                                        });
                                    } catch (Exception ex) {
                                        otaHandler.post(() -> {
                                            if (!dialogAlive[0]) return;
                                            if (bootAttempt[0] < 18) {
                                                bootAttempt[0]++;
                                                otaHandler.postDelayed(verifyBootTask[0], 3000);
                                            } else {
                                                btnRecheck.setEnabled(true);
                                            }
                                        });
                                    }
                                }).start();
                            };
                            otaHandler.postDelayed(verifyBootTask[0], 10000);
                        } else if (st.contains("fail") || st.contains("reject")) {
                            progressWrap.setVisibility(View.GONE);
                            tvStatus.setText("❌ Cập nhật OTA thất bại (" + st + ")");
                            tvStatus.setTextColor(Color.parseColor("#EF4444"));
                            tvDetail.setText(info.isEmpty() ? "Thiết bị vẫn an toàn ở phiên bản cũ (Auto Rollback)." : info);
                            btnRecheck.setEnabled(true);
                        } else {
                            progressWrap.setVisibility(View.VISIBLE);
                            if (st.contains("in-progress")) {
                                java.util.regex.Matcher m = java.util.regex.Pattern.compile("(\\d+)%").matcher(info);
                                if (m.find()) {
                                    int rawPct = Integer.parseInt(m.group(1));
                                    otaPct[0] = Math.min(90, Math.max(otaPct[0], (int) (rawPct * 0.90)));
                                } else if (info.toLowerCase().contains("complete")) {
                                    otaPct[0] = Math.max(otaPct[0], 90);
                                } else {
                                    otaPct[0] = Math.min(85, Math.max(otaPct[0] + 3, 10));
                                }
                            } else {
                                otaPct[0] = Math.max(otaPct[0], 5);
                            }
                            pbOta.setProgress(otaPct[0]);
                            tvProgPct.setText(otaPct[0] + "%");
                            String viState = st.contains("in-progress")
                                    ? ("⬇️ Đang tải Firmware... " + otaPct[0] + "%")
                                    : ("🚀 Đang kích hoạt lệnh OTA... " + otaPct[0] + "%");
                            tvStatus.setText(viState);
                            tvStatus.setTextColor(cPrimary);
                            tvDetail.setText("Đèn hồ cá sẽ thở màu Tím chậm trong lúc tải — không rút nguồn điện.");
                            otaHandler.postDelayed(pollStatusTask[0], 3000);
                        }
                    });
                } catch (Exception ex) {
                    otaHandler.post(() -> {
                        if (!dialogAlive[0]) return;
                        tvDetail.setText("Đang chờ phản hồi tiến trình OTA...");
                        otaHandler.postDelayed(pollStatusTask[0], 4000);
                    });
                }
            }).start();
        };

        final Runnable checkOtaTask = () -> {
            if (!dialogAlive[0]) return;
            btnUpdate.setVisibility(View.GONE);
            btnRecheck.setEnabled(false);
            tvStatus.setText("⏳ Đang kiểm tra bản cập nhật mới...");
            tvStatus.setTextColor(cText);
            tvDetail.setText("Đang kết nối ESP RainMaker Cloud...");
            if (accessToken == null || accessToken.isEmpty()) {
                tvStatus.setText("⚠️ Chưa có phiên đăng nhập Cloud");
                tvDetail.setText("Vui lòng đăng nhập lại tài khoản để kiểm tra OTA.");
                btnRecheck.setEnabled(true);
                return;
            }
            new Thread(() -> {
                try {
                    String resp = performOtaHttpRequest("GET", baseApi + "/user/nodes/ota_update?node_id=" + nodeId, accessToken, null);
                    JSONObject obj = new JSONObject(resp);
                    String statusStr = obj.optString("status", "").toLowerCase();
                    String newFw = obj.optString("fw_version", "");
                    String jobId = obj.optString("ota_job_id", "");
                    if (jobId.isEmpty()) jobId = obj.optString("job_id", "");
                    String desc = obj.optString("description", "").trim();
                    boolean available = obj.optBoolean("ota_available", false)
                            || "true".equalsIgnoreCase(obj.optString("ota_available", ""))
                            || "available".equals(statusStr)
                            || !newFw.isEmpty();
                    long fileSize = obj.optLong("file_size", 0);
                    String sizeStr = fileSize > 0 ? String.format(java.util.Locale.US, "%.2f MB", fileSize / (1024.0 * 1024.0)) : "";
                    final String finalJobId = jobId;
                    final String finalNewFw = newFw;
                    final String finalDesc = desc;
                    final String finalSizeStr = sizeStr;
                    final boolean finalAvailable = available;
                    otaHandler.post(() -> {
                        if (!dialogAlive[0]) return;
                        btnRecheck.setEnabled(true);
                        if (finalAvailable && !finalJobId.isEmpty()) {
                            pendingJobId[0] = finalJobId;
                            pendingNewVer[0] = finalNewFw.isEmpty() ? "bản mới" : (finalNewFw.startsWith("v") || finalNewFw.startsWith("V") ? finalNewFw : ("v" + finalNewFw));
                            tvStatus.setText("🎉 Đã có phiên bản mới: " + pendingNewVer[0]);
                            tvStatus.setTextColor(Color.parseColor("#10B981"));
                            StringBuilder detailSb = new StringBuilder();
                            detailSb.append("Hiện tại: ").append(curFwFinal).append("  →  Mới: ").append(pendingNewVer[0]);
                            if (!finalSizeStr.isEmpty()) detailSb.append(" (").append(finalSizeStr).append(")");
                            if (!finalDesc.isEmpty()) detailSb.append("\nGhi chú: ").append(finalDesc);
                            detailSb.append("\nBấm \"Cập nhật ngay\" để xác nhận tải xuống ESP32-C3.");
                            tvDetail.setText(detailSb.toString());
                            btnUpdate.setVisibility(View.VISIBLE);
                            btnUpdate.setEnabled(true);
                        } else {
                            tvStatus.setText("✅ Thiết bị đang ở phiên bản mới nhất (" + curFwFinal + ")");
                            tvStatus.setTextColor(Color.parseColor("#10B981"));
                            tvDetail.setText("Chưa có bản cập nhật mới nào chờ phê duyệt trên ESP RainMaker Dashboard.");
                        }
                    });
                } catch (Exception ex) {
                    otaHandler.post(() -> {
                        if (!dialogAlive[0]) return;
                        btnRecheck.setEnabled(true);
                        tvStatus.setText("⚠️ Không thể kiểm tra bản cập nhật");
                        tvStatus.setTextColor(Color.parseColor("#F59E0B"));
                        tvDetail.setText("Kiểm tra kết nối Internet của điện thoại (" + ex.getMessage() + ")");
                    });
                }
            }).start();
        };

        btnRecheck.setOnClickListener(v -> checkOtaTask.run());
        btnUpdate.setOnClickListener(v -> {
            if (pendingJobId[0] == null) return;
            btnUpdate.setEnabled(false);
            btnUpdate.setVisibility(View.GONE);
            btnRecheck.setEnabled(false);
            tvStatus.setText("🚀 Đang gửi xác nhận cập nhật lên Cloud...");
            tvStatus.setTextColor(cPrimary);
            new Thread(() -> {
                try {
                    JSONObject body = new JSONObject();
                    body.put("node_id", nodeId);
                    body.put("ota_job_id", pendingJobId[0]);
                    performOtaHttpRequest("POST", baseApi + "/user/nodes/ota_update", accessToken, body.toString());
                    otaHandler.post(() -> {
                        if (!dialogAlive[0]) return;
                        tvStatus.setText("⬇️ Đã xác nhận! Đang tải Firmware mới...");
                        tvDetail.setText("Đèn sẽ thở màu Tím chậm trong lúc tải (~30–60 giây). Không rút nguồn điện.");
                        otaHandler.postDelayed(pollStatusTask[0], 3000);
                    });
                } catch (Exception ex) {
                    otaHandler.post(() -> {
                        if (!dialogAlive[0]) return;
                        btnRecheck.setEnabled(true);
                        tvStatus.setText("❌ Gửi lệnh OTA thất bại");
                        tvStatus.setTextColor(Color.parseColor("#EF4444"));
                        tvDetail.setText(ex.getMessage());
                    });
                }
            }).start();
        });

        checkOtaTask.run();
    }

    private void showInsightsDashboardDialog() {
        boolean isOn = powerParam != null && powerParam.getSwitchStatus();
        boolean isEco = !isOn;
        int currentBright = sbDetailBrightness != null ? sbDetailBrightness.getProgress() : 62;
        if (telemetryHistory.isEmpty()) {
            pushTelemetrySample(isOn ? currentBright : 0);
        }
        if (eventLogHistory.isEmpty()) {
            recordInsightsEvent("Đồng bộ ESP32-C3 (" + (isOn ? "Bật " + currentBright + "%" : "Chế độ chờ") + ")");
        }

        String cpuVal = isEco ? "10 MHz" : "80 MHz";
        String heapVal = "92 KB";
        int heapKb = 92;
        String rssiVal = "-65 dBm";
        int rssiNum = -65;

        if (insightsParam != null && insightsParam.getLabelValue() != null && insightsParam.getLabelValue().contains("|")) {
            String[] parts = insightsParam.getLabelValue().split("\\|");
            if (parts.length >= 3) {
                cpuVal = parts[0].trim();
                heapVal = parts[1].trim();
                rssiVal = parts[2].trim();
                try {
                    heapKb = Integer.parseInt(heapVal.replaceAll("[^0-9]", ""));
                } catch (NumberFormatException ignored) {}
                try {
                    rssiNum = Integer.parseInt(rssiVal.replaceAll("[^0-9-]", ""));
                } catch (NumberFormatException ignored) {}
            }
        }
        String rssiQuality;
        int cWifiColor;
        if (rssiNum >= -60) {
            rssiQuality = "Rất mạnh";
            cWifiColor = Color.parseColor("#10B981");
        } else if (rssiNum >= -72) {
            rssiQuality = "Tốt";
            cWifiColor = Color.parseColor("#06B6D4");
        } else if (rssiNum >= -82) {
            rssiQuality = "Trung bình";
            cWifiColor = Color.parseColor("#F59E0B");
        } else {
            rssiQuality = "Yếu";
            cWifiColor = Color.parseColor("#EF4444");
        }
        boolean heapHealthy = heapKb >= 40;
        String heapStatus = heapHealthy ? "Ổn định" : "Hơi thấp";
        int cHeapColor = heapHealthy ? Color.parseColor("#10B981") : Color.parseColor("#F59E0B");

        String pmLabel = isEco ? "Tiết kiệm điện" : "Hoạt động";
        String pmSub = isEco ? "DFS • Light Sleep" : (cpuVal + " • Hiệu năng");
        int cPmColor = isEco ? Color.parseColor("#10B981") : androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.colorPrimary);

        boolean isLocal = espApp.localDeviceMap.containsKey(device.getNodeId());
        String connVal = isLocal ? "Local LAN" : "Cloud MQTT";
        String connSub = isLocal ? "mDNS • Phản hồi nhanh" : "AWS TLS • Từ xa";

        // DayNight-adaptive semantic colors (100% readable in both Light & Dark modes)
        int cText = androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.color_text);
        int cSub = androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.color_text_secondary);
        int cPrimary = androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.colorPrimary);
        int cCardBg = androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.surface_container_low);
        int cBorder = androidx.core.content.ContextCompat.getColor(EspDeviceActivity.this, R.color.color_border);
        int cFill = (cPrimary & 0x00FFFFFF) | 0x26000000;

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        int pad = dpToPx(14);
        root.setPadding(pad, dpToPx(8), pad, dpToPx(4));

        // 0. Friendly Device Health Summary Banner
        boolean allGood = (rssiNum >= -78 && heapHealthy);
        String healthHeadline = allGood
                ? "🟢 Thiết bị hoạt động khỏe mạnh"
                : (rssiNum < -78 ? "🟡 Sóng Wi-Fi hơi yếu — nên đặt gần router" : "🟡 Bộ nhớ RAM đang ở mức thấp");
        TextView tvHealthBanner = new TextView(this);
        tvHealthBanner.setText(healthHeadline);
        tvHealthBanner.setTextSize(12);
        tvHealthBanner.setTypeface(null, Typeface.BOLD);
        tvHealthBanner.setTextColor(allGood ? Color.parseColor("#10B981") : Color.parseColor("#F59E0B"));
        tvHealthBanner.setBackground(makeInsightCardBg(cCardBg, allGood ? Color.parseColor("#10B981") : Color.parseColor("#F59E0B"), 10));
        tvHealthBanner.setPadding(dpToPx(12), dpToPx(8), dpToPx(12), dpToPx(8));
        LinearLayout.LayoutParams bp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        bp.bottomMargin = dpToPx(10);
        tvHealthBanner.setLayoutParams(bp);
        root.addView(tvHealthBanner);

        // 1. Friendly 2x2 Device Health Grid (plain Vietnamese status + real technical metric underneath)
        String[][][] gridData = new String[][][]{
                {{"📶 Tín hiệu Wi-Fi", rssiQuality, rssiVal}, {"💾 Bộ nhớ (RAM)", heapKb + " KB trống", heapStatus}},
                {{"⚡ Năng lượng", pmLabel, pmSub}, {"🔒 Đường truyền", connVal, connSub}}
        };
        int[][] gridColors = new int[][]{
                {cWifiColor, cHeapColor},
                {cPmColor, cPrimary}
        };
        for (int r = 0; r < 2; r++) {
            LinearLayout rowLayout = new LinearLayout(this);
            rowLayout.setOrientation(LinearLayout.HORIZONTAL);
            if (r > 0) rowLayout.setPadding(0, dpToPx(8), 0, 0);

            for (int c = 0; c < 2; c++) {
                LinearLayout tile = new LinearLayout(this);
                tile.setOrientation(LinearLayout.VERTICAL);
                tile.setBackground(makeInsightCardBg(cCardBg, cBorder, 12));
                tile.setPadding(dpToPx(10), dpToPx(8), dpToPx(10), dpToPx(8));
                LinearLayout.LayoutParams tp = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f);
                if (c == 0) tp.setMarginEnd(dpToPx(8));
                tile.setLayoutParams(tp);

                TextView tvLabel = new TextView(this);
                tvLabel.setText(gridData[r][c][0]);
                tvLabel.setTextSize(11);
                tvLabel.setTextColor(cSub);

                TextView tvMetric = new TextView(this);
                tvMetric.setText(gridData[r][c][1]);
                tvMetric.setTextSize(14);
                tvMetric.setTypeface(null, Typeface.BOLD);
                tvMetric.setTextColor(gridColors[r][c]);
                tvMetric.setPadding(0, dpToPx(2), 0, 0);

                TextView tvMeta = new TextView(this);
                tvMeta.setText(gridData[r][c][2]);
                tvMeta.setTextSize(10);
                tvMeta.setTypeface(Typeface.MONOSPACE);
                tvMeta.setTextColor(cSub);

                tile.addView(tvLabel);
                tile.addView(tvMetric);
                tile.addView(tvMeta);
                rowLayout.addView(tile);
            }
            root.addView(rowLayout);
        }

        // 2. Compact Live Brightness & Power Chart
        TextView tvChartTitle = new TextView(this);
        tvChartTitle.setText("📈 Mức độ sáng theo thời gian (%)");
        tvChartTitle.setTextSize(12);
        tvChartTitle.setTypeface(null, Typeface.BOLD);
        tvChartTitle.setTextColor(cText);
        tvChartTitle.setPadding(0, dpToPx(12), 0, dpToPx(6));
        root.addView(tvChartTitle);

        final ArrayList<Integer> points = new ArrayList<>(telemetryHistory);
        View chartView = new View(this) {
            private final Paint gridPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
            private final Paint linePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
            private final Paint fillPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
            private final Paint dotPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
            private final Paint textPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
            private final Path linePath = new Path();
            private final Path fillPath = new Path();

            {
                gridPaint.setColor(cBorder);
                gridPaint.setStrokeWidth(dpToPx(1));

                linePaint.setColor(cPrimary);
                linePaint.setStyle(Paint.Style.STROKE);
                linePaint.setStrokeWidth(dpToPx(2));

                fillPaint.setColor(cFill);
                fillPaint.setStyle(Paint.Style.FILL);

                dotPaint.setColor(cPrimary);
                dotPaint.setStyle(Paint.Style.FILL);

                textPaint.setColor(cSub);
                textPaint.setTextSize(dpToPx(9));
                textPaint.setTypeface(Typeface.MONOSPACE);
            }

            @Override
            protected void onDraw(Canvas canvas) {
                super.onDraw(canvas);
                int w = getWidth();
                int h = getHeight();
                int leftPad = dpToPx(30);
                int rightPad = dpToPx(10);
                int topPad = dpToPx(10);
                int bottomPad = dpToPx(12);
                int chartW = w - leftPad - rightPad;
                int chartH = h - topPad - bottomPad;

                int[] levels = new int[]{100, 50, 0};
                for (int lv : levels) {
                    float y = topPad + chartH * (1f - lv / 100f);
                    canvas.drawLine(leftPad, y, w - rightPad, y, gridPaint);
                    canvas.drawText(lv + "%", dpToPx(4), y + dpToPx(3), textPaint);
                }

                if (points.size() < 2) return;
                linePath.reset();
                fillPath.reset();

                float stepX = (float) chartW / (points.size() - 1);
                for (int i = 0; i < points.size(); i++) {
                    float x = leftPad + i * stepX;
                    float y = topPad + chartH * (1f - (points.get(i) / 100f));
                    if (i == 0) {
                        linePath.moveTo(x, y);
                        fillPath.moveTo(x, topPad + chartH);
                        fillPath.lineTo(x, y);
                    } else {
                        linePath.lineTo(x, y);
                        fillPath.lineTo(x, y);
                    }
                }
                fillPath.lineTo(leftPad + chartW, topPad + chartH);
                fillPath.close();

                canvas.drawPath(fillPath, fillPaint);
                canvas.drawPath(linePath, linePaint);

                for (int i = 0; i < points.size(); i++) {
                    float x = leftPad + i * stepX;
                    float y = topPad + chartH * (1f - (points.get(i) / 100f));
                    canvas.drawCircle(x, y, dpToPx(3), dotPaint);
                }
            }
        };
        chartView.setBackground(makeInsightCardBg(cCardBg, cBorder, 12));
        chartView.setLayoutParams(new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, dpToPx(96)));
        root.addView(chartView);

        // 3. Compact Recent Events (max 3 latest lines)
        TextView tvLogTitle = new TextView(this);
        tvLogTitle.setText("📋 Hoạt động gần đây");
        tvLogTitle.setTextSize(12);
        tvLogTitle.setTypeface(null, Typeface.BOLD);
        tvLogTitle.setTextColor(cText);
        tvLogTitle.setPadding(0, dpToPx(12), 0, dpToPx(6));
        root.addView(tvLogTitle);

        TextView tvLogs = new TextView(this);
        StringBuilder sb = new StringBuilder();
        int maxLogs = Math.min(3, eventLogHistory.size());
        for (int i = 0; i < maxLogs; i++) {
            if (i > 0) sb.append("\n");
            sb.append(eventLogHistory.get(i));
        }
        tvLogs.setText(sb.toString());
        tvLogs.setTextSize(11);
        tvLogs.setTypeface(Typeface.MONOSPACE);
        tvLogs.setTextColor(cText);
        tvLogs.setBackground(makeInsightCardBg(cCardBg, cBorder, 12));
        tvLogs.setPadding(dpToPx(10), dpToPx(8), dpToPx(10), dpToPx(8));
        root.addView(tvLogs);

        new AlertDialog.Builder(this)
                .setTitle("Sức khỏe thiết bị • ESP Insights")
                .setView(root)
                .setPositiveButton("Đóng", null)
                .show();
    }

    private void showLoading() {

        progressBar.setVisibility(View.VISIBLE);
        swipeRefreshLayout.setVisibility(View.GONE);
    }

    private void hideLoading() {

        progressBar.setVisibility(View.GONE);
        swipeRefreshLayout.setVisibility(View.VISIBLE);
    }

    public void showParamUpdateLoading(String msg) {
        rlParam.setAlpha(0.3f);
        rlProgress.setVisibility(View.VISIBLE);
        TextView progressText = findViewById(R.id.tv_loading);
        progressText.setText(msg);
        getWindow().setFlags(WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE,
                WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE);
    }

    public void hideParamUpdateLoading() {
        rlParam.setAlpha(1);
        rlProgress.setVisibility(View.GONE);
        getWindow().clearFlags(WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE);
    }

    private void animateTapPop(View v) {
        if (v == null) return;
        v.animate().cancel();
        v.setScaleX(0.92f);
        v.setScaleY(0.92f);
        v.animate()
                .scaleX(1.0f)
                .scaleY(1.0f)
                .setDuration(220)
                .setInterpolator(new OvershootInterpolator(2.0f))
                .start();
    }

    private void startHaloPulse() {
        if (haloGlow == null) return;
        haloGlow.setVisibility(View.VISIBLE);
        if (haloPulseAnimator != null && haloPulseAnimator.isRunning()) {
            return;
        }
        ObjectAnimator scaleX = ObjectAnimator.ofFloat(haloGlow, "scaleX", 0.94f, 1.10f);
        scaleX.setRepeatCount(ValueAnimator.INFINITE);
        scaleX.setRepeatMode(ValueAnimator.REVERSE);
        scaleX.setDuration(1800);

        ObjectAnimator scaleY = ObjectAnimator.ofFloat(haloGlow, "scaleY", 0.94f, 1.10f);
        scaleY.setRepeatCount(ValueAnimator.INFINITE);
        scaleY.setRepeatMode(ValueAnimator.REVERSE);
        scaleY.setDuration(1800);

        ObjectAnimator alpha = ObjectAnimator.ofFloat(haloGlow, "alpha", 0.50f, 1.0f);
        alpha.setRepeatCount(ValueAnimator.INFINITE);
        alpha.setRepeatMode(ValueAnimator.REVERSE);
        alpha.setDuration(1800);

        haloPulseAnimator = new AnimatorSet();
        haloPulseAnimator.playTogether(scaleX, scaleY, alpha);
        haloPulseAnimator.start();
    }

    private void stopHaloPulse() {
        if (haloPulseAnimator != null) {
            haloPulseAnimator.cancel();
            haloPulseAnimator = null;
        }
        if (haloGlow != null) {
            haloGlow.setScaleX(1.0f);
            haloGlow.setScaleY(1.0f);
            haloGlow.setAlpha(1.0f);
            haloGlow.setVisibility(View.INVISIBLE);
        }
    }
}
