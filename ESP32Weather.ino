#include <lvgl.h>
#include <TFT_eSPI.h>

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

TFT_eSPI tft = TFT_eSPI();

// Replace with your network credentials
const char* ssid = "Franks3yMakes";
const char* password = "PWORD";

// Specify the timezone you want to get the time for: https://timeapi.io/api/TimeZone/AvailableTimeZones
// Timezone example for Portugal: "Europe/Lisbon"
const char* timezone = "Australia/NSW";

// Weather JSON Link
const char* url = "https://api.open-meteo.com/v1/forecast?latitude=-32.7331&longitude=151.5574&daily=apparent_temperature_max,apparent_temperature_min&current=apparent_temperature&timezone=auto&forecast_days=1";

// Store date and time
String current_date;
String current_time;

//Store apparent temp
float apparentTemp = 0.0;
float apparentTempMax = 0.0;
float apparentTempMin = 0.0;

//Weather timer
unsigned long lastWeatherUpdate = 0;
const unsigned long weatherInterval = 600000; // 10 minutes

// Store hour, minute, second
static int32_t hour;
static int32_t minute;
static int32_t second;
bool sync_time_date = false;

#define SCREEN_WIDTH 240
#define SCREEN_HEIGHT 320

#define DRAW_BUF_SIZE (SCREEN_WIDTH * SCREEN_HEIGHT / 10 * (LV_COLOR_DEPTH / 16))
uint32_t draw_buf[DRAW_BUF_SIZE / 4];

// If logging is enabled, it will inform the user about what is happening in the library
void log_print(lv_log_level_t level, const char * buf) {
  LV_UNUSED(level);
  Serial.println(buf);
  Serial.flush();
}

String format_time(int time) {
  return (time < 10) ? "0" + String(time) : String(time);
}

static lv_obj_t * text_label_time;
static lv_obj_t * text_label_date;
static lv_obj_t * text_label_cur_temp;
static lv_obj_t * text_label_max_temp;
static lv_obj_t * text_label_min_temp;

static void timer_cb(lv_timer_t * timer){
  LV_UNUSED(timer);
  second++;
  if(second > 59) {
    second = 0;
    minute++;
    if(minute > 59) {
      minute = 0;
      hour++;
      sync_time_date = true;
      Serial.println(sync_time_date);
      Serial.println("\n\n\n\n\n\n\n\n");
      if(hour > 23) {
        hour = 0;
      }
    }
  }

  String hour_time_f = format_time(hour);
  String minute_time_f = format_time(minute);
  String second_time_f = format_time(second);

  String final_time_str = String(hour_time_f) + ":" + String(minute_time_f) + ":"  + String(second_time_f);
  //Serial.println(final_time_str);
  lv_label_set_text(text_label_time, final_time_str.c_str());
  lv_label_set_text(text_label_date, current_date.c_str());
}

void lv_create_main_gui(void) {
  // Get the time and date from TimeAPI.io
  while(hour==0 && minute==0 && second==0) {
    get_date_and_time();
  }
  Serial.println("Current Time: " + current_time);
  Serial.println("Current Date: " + current_date);

  lv_timer_t * timer = lv_timer_create(timer_cb, 1000, NULL);
  lv_timer_ready(timer);

  // Set the background color to black
  lv_obj_set_style_bg_color(lv_scr_act(), lv_color_black(), LV_STATE_DEFAULT);

  // Create a text label for the time aligned center
  text_label_time = lv_label_create(lv_screen_active());
  lv_label_set_text(text_label_time, "");
  lv_obj_align(text_label_time, LV_ALIGN_CENTER, 0, -60);
  // Set font type and size
  static lv_style_t style_text_label;
  lv_style_init(&style_text_label);
  lv_style_set_text_font(&style_text_label, &lv_font_montserrat_48);
  lv_obj_add_style(text_label_time, &style_text_label, 0);
  lv_obj_set_style_text_color((lv_obj_t*) text_label_time, lv_color_white(), 0);

  // Date label
  text_label_date = lv_label_create(lv_screen_active());
  lv_obj_align(text_label_date, LV_ALIGN_CENTER, 0, -20);
  lv_label_set_text(text_label_date, current_date.c_str());
  // Set font type and size
  static lv_style_t style_text_label2;
  lv_style_init(&style_text_label2);
  lv_style_set_text_font(&style_text_label2, &lv_font_montserrat_24);
  lv_obj_add_style(text_label_date, &style_text_label2, 0); 
  lv_obj_set_style_text_color((lv_obj_t*) text_label_date, lv_palette_main(LV_PALETTE_GREY), 0);

  // Current Temperature label
  text_label_cur_temp = lv_label_create(lv_screen_active());
  lv_obj_align(text_label_cur_temp, LV_ALIGN_CENTER, 0, 30);
  lv_label_set_text_fmt(text_label_cur_temp, "%.1f°C", apparentTemp);
  // Set font type and size
  static lv_style_t style_text_label3;
  lv_style_init(&style_text_label3);
  lv_style_set_text_font(&style_text_label3, &lv_font_montserrat_36);
  lv_obj_add_style(text_label_cur_temp, &style_text_label3, 0); 
  lv_obj_set_style_text_color((lv_obj_t*) text_label_cur_temp, lv_color_make(255, 120, 0), 0);

  // Min\Max Temperature label
  text_label_max_temp = lv_label_create(lv_screen_active());
  lv_obj_align(text_label_max_temp, LV_ALIGN_CENTER, 0, 70);

  //Enable Recolor
  lv_label_set_recolor(text_label_max_temp, true);

  //Format Max/Min with colors
  lv_label_set_text_fmt(text_label_max_temp, "#FF4000 %.1f°C# #a8a8a8 /# #36eb6FF %.1f°C#", apparentTempMax, apparentTempMin);

  // Set font type and size
  static lv_style_t style_text_label4;
  lv_style_init(&style_text_label4);
  lv_style_set_text_font(&style_text_label4, &lv_font_montserrat_30);
  lv_obj_add_style(text_label_max_temp, &style_text_label4, 0); 

}

void get_date_and_time() {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;

    // Construct the API endpoint
    String url = String("https://timeapi.io/api/Time/current/zone?timeZone=") + timezone;
    http.begin(url);
    int httpCode = http.GET(); // Make the GET request

    if (httpCode > 0) {
      // Check for the response
      if (httpCode == HTTP_CODE_OK) {
        String payload = http.getString();
        //Serial.println("Time information:");
        //Serial.println(payload);
        // Parse the JSON to extract the time
        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, payload);
        if (!error) {
          current_date = String(doc["date"]);
          current_time = String(doc["time"]);
          hour = doc["hour"];
          minute = doc["minute"];
          second = doc["seconds"];
        } else {
          Serial.print("deserializeJson() failed: ");
          Serial.println(error.c_str());
        }
      }
    } else {
      Serial.printf("GET request failed, error: %s\n", http.errorToString(httpCode).c_str());
      sync_time_date = true;
    }
    http.end(); // Close connection
  } else {
    Serial.println("Not connected to Wi-Fi");
  }
}

void getWeather() {

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi not connected");
    return;
  }

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;

  if (!http.begin(client, url)) {
    Serial.println("HTTP begin failed");
    return;
  }

  int httpCode = http.GET();
  Serial.printf("HTTP Code: %d\n", httpCode);

  if (httpCode == HTTP_CODE_OK) {

    String payload = http.getString();

    Serial.println("---- RAW JSON ----");
    Serial.println(payload);
    Serial.println("------------------");

    DynamicJsonDocument doc(1024);
    DeserializationError error = deserializeJson(doc, payload);

    if (error) {
      Serial.print("JSON parse failed: ");
      Serial.println(error.c_str());
    } else {
      // set apparent temp variable & label
      apparentTemp =
        doc["current"]["apparent_temperature"].as<float>();

      Serial.print("Apparent Temp: ");
      Serial.println(apparentTemp);

      lv_label_set_text_fmt(text_label_cur_temp, "%.1f°C", apparentTemp);

      // set max temp variable & label
      apparentTempMax =
        doc["daily"]["apparent_temperature_max"][0].as<float>();

      Serial.print("Apparent Temp Max: ");
      Serial.println(apparentTempMax);
     
     // set min temp variable & label
      apparentTempMin =
        doc["daily"]["apparent_temperature_min"][0].as<float>();

      Serial.print("Apparent Temp Min: ");
      Serial.println(apparentTempMin);

      // Update Max / Min label with recolor
      lv_label_set_text_fmt(text_label_max_temp, "#FF4000 %.1f°C# #a8a8a8 /# #6eb6FF %.1f°C#", apparentTempMax, apparentTempMin);

    }

  } else {
    Serial.println("HTTP GET failed");
  }

  http.end();
}

void setup() {
  String LVGL_Arduino = String("LVGL Library Version: ") + lv_version_major() + "." + lv_version_minor() + "." + lv_version_patch();
  Serial.begin(115200);
  Serial.println(LVGL_Arduino);

  tft.init();         // Initialize the display
  tft.setRotation(0); // Set the rotation (adjust as needed)
  tft.fillScreen(TFT_GREEN); // Fill the screen with green

  // Connect to Wi-Fi
  WiFi.begin(ssid, password);
  Serial.print("Connecting");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.print("\nConnected to Wi-Fi network with IP Address: ");
  Serial.println(WiFi.localIP());
  
  // Start LVGL
  lv_init();
  // Register print function for debugging
  lv_log_register_print_cb(log_print);

  // Create a display object
  lv_display_t * disp;
  // Initialize the TFT display using the TFT_eSPI library
  disp = lv_tft_espi_create(SCREEN_WIDTH, SCREEN_HEIGHT, draw_buf, sizeof(draw_buf));
  lv_display_set_rotation(disp, LV_DISPLAY_ROTATION_270);
  
  // Function to draw the GUI
  lv_create_main_gui();
  // sET sYSTEM tIME
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  Serial.println("Waiting for NTP time");
  while (time(nullptr) < 1670000000) { // wait until time is valid
      delay(500);
  }

  //Get Weather
  getWeather();
}

void loop() {

  // Get the time and date from TimeAPI.io
  if(sync_time_date) {
    sync_time_date = false;
    get_date_and_time();
    while(hour==0 && minute==0 && second==0) {
      get_date_and_time();
    }
  }

  lv_task_handler();  // let the GUI do its work
  lv_tick_inc(5);     // tell LVGL how much time has passed
  delay(5);           // let this time pass
  
  //Weather Refresh timer
  if (millis() - lastWeatherUpdate > weatherInterval) {
  lastWeatherUpdate = millis();
  getWeather();
}
}