// Copyright 2021 Espressif Systems (Shanghai) PTE LTD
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

import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.os.Bundle;
import android.speech.RecognizerIntent;
import android.text.TextUtils;
import android.view.View;
import android.widget.RelativeLayout;
import android.widget.TextView;
import android.widget.Toast;

import androidx.annotation.Nullable;
import androidx.appcompat.app.AlertDialog;
import androidx.appcompat.app.AppCompatActivity;

import com.espressif.EspApplication;
import com.espressif.NetworkApiManager;
import com.espressif.cloudapi.ApiResponseListener;
import com.espressif.rainmaker.BuildConfig;
import com.espressif.rainmaker.R;
import com.espressif.ui.models.Device;
import com.espressif.ui.models.EspNode;
import com.google.gson.JsonObject;

import java.util.ArrayList;
import java.util.Locale;
import java.util.Map;

public class VoiceServicesActivity extends AppCompatActivity {

    private static final int REQ_CODE_SPEECH_INPUT = 201;

    private RelativeLayout rlAlexa, rlGva;
    private View btnVoiceBack, btnStartSpeech;
    private View chipVoiceOn, chipVoiceOff, chipVoiceWarm, chipVoiceOcean;
    private TextView tvVoicePrompt, tvVoiceRecognized;
    private EspApplication espApp;
    private NetworkApiManager networkApiManager;

    @Override
    public void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_voice_services);
        espApp = (EspApplication) getApplicationContext();
        networkApiManager = new NetworkApiManager(getApplicationContext());
        initViews();
    }

    private void initViews() {
        btnVoiceBack = findViewById(R.id.btn_voice_back);
        if (btnVoiceBack != null) {
            btnVoiceBack.setOnClickListener(v -> finish());
        }

        btnStartSpeech = findViewById(R.id.btn_start_speech);
        tvVoicePrompt = findViewById(R.id.tv_voice_prompt);
        tvVoiceRecognized = findViewById(R.id.tv_voice_recognized);

        chipVoiceOn = findViewById(R.id.chip_voice_on);
        chipVoiceOff = findViewById(R.id.chip_voice_off);
        chipVoiceWarm = findViewById(R.id.chip_voice_warm);
        chipVoiceOcean = findViewById(R.id.chip_voice_ocean);

        if (btnStartSpeech != null) {
            btnStartSpeech.setOnClickListener(v -> startVoiceRecognition());
        }

        if (chipVoiceOn != null) {
            chipVoiceOn.setOnClickListener(v -> executeVoicePhrase("Bật đèn"));
        }
        if (chipVoiceOff != null) {
            chipVoiceOff.setOnClickListener(v -> executeVoicePhrase("Tắt đèn"));
        }
        if (chipVoiceWarm != null) {
            chipVoiceWarm.setOnClickListener(v -> executeVoicePhrase("Chế độ đọc sách ấm 70%"));
        }
        if (chipVoiceOcean != null) {
            chipVoiceOcean.setOnClickListener(v -> executeVoicePhrase("Màu xanh Ocean Blue"));
        }

        rlAlexa = findViewById(R.id.rl_alexa);
        rlGva = findViewById(R.id.rl_gva);
        if (rlAlexa != null) rlAlexa.setOnClickListener(alexaClickListener);
        if (rlGva != null) rlGva.setOnClickListener(gvaClickListener);
    }

    private void startVoiceRecognition() {
        Intent intent = new Intent(RecognizerIntent.ACTION_RECOGNIZE_SPEECH);
        intent.putExtra(RecognizerIntent.EXTRA_LANGUAGE_MODEL, RecognizerIntent.LANGUAGE_MODEL_FREE_FORM);
        intent.putExtra(RecognizerIntent.EXTRA_LANGUAGE, "vi-VN");
        intent.putExtra(RecognizerIntent.EXTRA_PROMPT, "Nói lệnh điều khiển đèn (VD: Bật đèn, Tắt đèn, Màu xanh)...");
        try {
            startActivityForResult(intent, REQ_CODE_SPEECH_INPUT);
        } catch (ActivityNotFoundException e) {
            Toast.makeText(this, "Máy ảo chưa cài dịch vụ Micro của Google, hãy chọn nhanh các chip giọng nói bên dưới!", Toast.LENGTH_SHORT).show();
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, @Nullable Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == REQ_CODE_SPEECH_INPUT && resultCode == RESULT_OK && data != null) {
            ArrayList<String> result = data.getStringArrayListExtra(RecognizerIntent.EXTRA_RESULTS);
            if (result != null && !result.isEmpty()) {
                executeVoicePhrase(result.get(0));
            }
        }
    }

    private void executeVoicePhrase(String phrase) {
        String lower = phrase.toLowerCase(Locale.ROOT);
        if (tvVoicePrompt != null) {
            tvVoicePrompt.setText("Đã nhận lệnh: \"" + phrase + "\"");
        }

        JsonObject jsonParam = new JsonObject();
        String actionSummary;

        if (lower.contains("tắt") || lower.contains("off")) {
            jsonParam.addProperty("Power", false);
            actionSummary = "✓ Đã gửi lệnh TẮT ĐÈN tới ESP32-C3";
        } else if (lower.contains("đọc sách") || lower.contains("ấm") || lower.contains("vàng") || lower.contains("warm")) {
            jsonParam.addProperty("Power", true);
            jsonParam.addProperty("Hue", 40);
            jsonParam.addProperty("Saturation", 80);
            jsonParam.addProperty("Brightness", 70);
            actionSummary = "✓ Đã chuyển sang chế độ Đọc sách (Warm 70%)";
        } else if (lower.contains("xanh") || lower.contains("ocean") || lower.contains("blue")) {
            jsonParam.addProperty("Power", true);
            jsonParam.addProperty("Hue", 195);
            jsonParam.addProperty("Saturation", 100);
            actionSummary = "✓ Đã chuyển sang màu Ocean Blue (#00F0FF)";
        } else if (lower.contains("đỏ") || lower.contains("red") || lower.contains("sunset")) {
            jsonParam.addProperty("Power", true);
            jsonParam.addProperty("Hue", 18);
            jsonParam.addProperty("Saturation", 90);
            actionSummary = "✓ Đã chuyển sang màu Sunset Cam Đỏ";
        } else {
            jsonParam.addProperty("Power", true);
            actionSummary = "✓ Đã gửi lệnh BẬT ĐÈN tới ESP32-C3";
        }

        if (tvVoiceRecognized != null) {
            tvVoiceRecognized.setText(actionSummary);
        }

        if (espApp != null && espApp.nodeMap != null && !espApp.nodeMap.isEmpty()) {
            for (Map.Entry<String, EspNode> entry : espApp.nodeMap.entrySet()) {
                String nodeId = entry.getKey();
                EspNode node = entry.getValue();
                if (node != null && node.getDevices() != null && !node.getDevices().isEmpty()) {
                    Device dev = node.getDevices().get(0);
                    JsonObject body = new JsonObject();
                    body.add(dev.getDeviceName(), jsonParam);
                    networkApiManager.updateParamValue(nodeId, body, new ApiResponseListener() {
                        @Override public void onSuccess(Bundle data) {}
                        @Override public void onResponseFailure(Exception exception) {}
                        @Override public void onNetworkFailure(Exception exception) {}
                    });
                }
            }
        }
        Toast.makeText(this, actionSummary, Toast.LENGTH_SHORT).show();
    }

    private View.OnClickListener alexaClickListener = new View.OnClickListener() {
        @Override
        public void onClick(View v) {
            String nullStr = "null";
            if ((!TextUtils.isEmpty(BuildConfig.AUTH_URL) && !nullStr.equalsIgnoreCase(BuildConfig.AUTH_URL))
                    && (!TextUtils.isEmpty(BuildConfig.ALEXA_CLIENT_ID) && !nullStr.equalsIgnoreCase(BuildConfig.ALEXA_CLIENT_ID))
                    && (!TextUtils.isEmpty(BuildConfig.ALEXA_CLIENT_SECRET) && !nullStr.equalsIgnoreCase(BuildConfig.ALEXA_CLIENT_SECRET))
                    && (!TextUtils.isEmpty(BuildConfig.ALEXA_RM_CLIENT_ID) && !nullStr.equalsIgnoreCase(BuildConfig.ALEXA_RM_CLIENT_ID))
                    && (!TextUtils.isEmpty(BuildConfig.ALEXA_REDIRECT_URL) && !nullStr.equalsIgnoreCase(BuildConfig.ALEXA_REDIRECT_URL))
                    && (!TextUtils.isEmpty(BuildConfig.SKILL_ID) && !nullStr.equalsIgnoreCase(BuildConfig.SKILL_ID))
                    && (!TextUtils.isEmpty(BuildConfig.SKILL_STAGE) && !nullStr.equalsIgnoreCase(BuildConfig.SKILL_STAGE))
                    && (!TextUtils.isEmpty(BuildConfig.ALEXA_ACCESS_TOKEN_URL) && !nullStr.equalsIgnoreCase(BuildConfig.ALEXA_ACCESS_TOKEN_URL))) {

                Intent intent = new Intent(VoiceServicesActivity.this, AlexaAppLinkingActivity.class);
                startActivity(intent);
            } else {
                new AlertDialog.Builder(VoiceServicesActivity.this)
                        .setTitle("Liên kết Amazon Alexa")
                        .setMessage("Hướng dẫn kết nối thiết bị Nexus IoT với Amazon Alexa:\n\n" +
                                "1. Mở ứng dụng Amazon Alexa trên điện thoại.\n" +
                                "2. Vào mục More → Skills & Games.\n" +
                                "3. Tìm kiếm \"ESP RainMaker\" và nhấn Enable to Use.\n" +
                                "4. Đăng nhập tài khoản của bạn để đồng bộ đèn tự động.")
                        .setPositiveButton("Thử giọng nói ngay", (d, w) -> startVoiceRecognition())
                        .setNegativeButton("Đóng", null)
                        .show();
            }
        }
    };

    private View.OnClickListener gvaClickListener = new View.OnClickListener() {
        @Override
        public void onClick(View v) {
            new AlertDialog.Builder(VoiceServicesActivity.this)
                    .setTitle("Google Assistant & Google Home")
                    .setMessage("Bạn có thể ra lệnh giọng nói trực tiếp ngay trong ứng dụng hoặc liên kết với Google Home:\n\n" +
                            "• Cách 1 (Trực tiếp): Nhấn \"Gọi Google Voice\" bên dưới để ra lệnh bằng giọng nói tiếng Việt.\n\n" +
                            "• Cách 2 (Google Home): Mở app Google Home → Thiết bị → + Thêm → Hoạt động với Google → Chọn \"ESP RainMaker\".")
                    .setPositiveButton("🎙️ Gọi Google Voice", (d, w) -> startVoiceRecognition())
                    .setNeutralButton("Mở Google Assistant", (d, w) -> {
                        try {
                            Intent intent = new Intent(Intent.ACTION_VOICE_COMMAND);
                            intent.setFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
                            startActivity(intent);
                        } catch (Exception e) {
                            startVoiceRecognition();
                        }
                    })
                    .setNegativeButton("Đóng", null)
                    .show();
        }
    };
}
