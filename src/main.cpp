#include <Adafruit_Fingerprint.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Keypad.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

//=============================================Forward declarations==================================


int getFingerprintIDez();
uint8_t getFingerprintEnroll(int id);
void handleAmountEntry();
void handleFingerprintScan();
void handlePINEntry();
void processTransaction();
void resetSystem();
bool verifyFingerprintOnServer(int fingerID);
bool verifyPIN(String pin, int fingerID);
float checkBalance(int fingerID);
bool processPayment(int fingerID, float amount, String pin);
void enrollFingerprint();
void showMainMenu();
void handleMainMenu();
void handleEnrollIDEntry();
bool registerFingerprintOnServer(int id);
void checkWiFiConnection();


//===============================================================sensor (17-TX, 18-RX)===============================


HardwareSerial  mySerial(1); 
Adafruit_Fingerprint finger = Adafruit_Fingerprint(&mySerial);

//================================================================WiFi  ya junior ====================================


const char* ssid = "w41k3rj";
const char* password = "12345678";

//===================================================Ngrok server nipange biometric com home mode ======================
//=======================================================================================================================
//=======================================================================================================================
//=======================================================================================================================
//=======================================================================================================================

const char* server = "biometric.nipange.com";
const int port = 8000;
const String verifyFingerEndpoint = "/verify_finger";
const String verifyPinEndpoint = "/verify_pin";
const String checkBalanceEndpoint = "/check_balance";
const String processPaymentEndpoint = "/process_payment";
const String registerFingerEndpoint = "/register_finger";

//=======================================================================================================================
//=======================================================================================================================
//=======================================================================================================================



#define LCD_I2C_SDA 41
#define LCD_I2C_SCL 42
LiquidCrystal_I2C lcd(0x27, 16, 2);



const byte ROWS = 4;
const byte COLS = 4;
char keys[ROWS][COLS] = {
  {'1','4','7','*'},
  {'2','5','8','0'},
  {'3','6','9','#'},
  {'A','B','C','D'}
};


byte rowPins[ROWS] = {1, 2, 3, 4};
byte colPins[COLS] = {5, 6, 7, 8};
Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);


//System state variables*************************************************************************************************
//=======================================================================================================================

String enteredAmount = "";
String enteredPIN = "";
String enteredID = "";
int currentFingerID = -1;

//******************************************************system states***************************************************
//=======================================================================================================================
//=======================================================================================================================

enum PaymentSystemState { 
  PS_MAIN_MENU,
  PS_WAIT_AMOUNT, 
  PS_WAIT_FINGER, 
  PS_WAIT_PIN, 
  PS_PROCESSING,
  PS_WAIT_ENROLL_ID,
  PS_ENROLL_FINGER
};

PaymentSystemState currentState = PS_MAIN_MENU;

void setup() {
  Serial.begin(115200);
  
  
  
  Wire.begin(LCD_I2C_SDA, LCD_I2C_SCL);
  lcd.init();
  lcd.backlight();
  lcd.print("INITIALIZING...");


  //&************************************************fingerprint sensor**************************************************

  mySerial.begin(57600, SERIAL_8N1, 17, 18);
  
  if (finger.verifyPassword()) {
    lcd.clear();
    lcd.print("FINGERPRINT: OK");
    delay(1000);
  } else {
    lcd.clear();
    lcd.print("FINGERPRINT FAIL");
    while(1) delay(1);
  }

  

  lcd.clear();
  lcd.print("CONNECTING WIFI");
  WiFi.begin(ssid, password);
  
  int retries = 0;
  while (WiFi.status() != WL_CONNECTED && retries < 20) {
    delay(500);
    lcd.print(".");
    retries++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    lcd.clear();
    lcd.print("WIFI CONNECTED");
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());
  } else {
    lcd.clear();
    lcd.print("WIFI FAILED");
    while(1) delay(1);
  }

  delay(1000);
  showMainMenu();
}

void loop() {
  checkWiFiConnection();
  
  switch(currentState) {
    case PS_MAIN_MENU:
      handleMainMenu();
      break;
    case PS_WAIT_AMOUNT:
      handleAmountEntry();
      break;
    case PS_WAIT_FINGER:
      handleFingerprintScan();
      break;
    case PS_WAIT_PIN:
      handlePINEntry();
      break;
    case PS_PROCESSING:
      break;
    case PS_WAIT_ENROLL_ID:
      handleEnrollIDEntry();
      break;
    case PS_ENROLL_FINGER:
      enrollFingerprint();
      break;
  }
  delay(50);
}

void checkWiFiConnection() {
  if (WiFi.status() != WL_CONNECTED) {
    lcd.clear();
    lcd.print("RECONNECTING WIFI");
    WiFi.disconnect();
    WiFi.begin(ssid, password);
    int retries = 0;
    while (WiFi.status() != WL_CONNECTED && retries < 10) {
      delay(500);
      lcd.print(".");
      retries++;
    }
    if (WiFi.status() == WL_CONNECTED) {
      lcd.clear();
      lcd.print("WIFI RECONNECTED");
      delay(1000);
      showMainMenu();
    } else {
      lcd.clear();
      lcd.print("WIFI FAILED");
      delay(1000);
    }
  }
}

bool registerFingerprintOnServer(int id) {
  if (WiFi.status() != WL_CONNECTED) {
    lcd.clear();
    lcd.print("NO INTERNET");
    delay(1000);
    return false;
  }

  WiFiClientSecure client;
  HTTPClient http;
  client.setInsecure();
  

  ////=======================================================================================================================
  //================================================REGISRATION FINGER  FINGER END POINT=====================================
  //=========================================================================================================================
  //==========================================================================================================================
  //*********************************************************************************************************************== */


  String url = "https://" + String(server) + registerFingerEndpoint;
  Serial.println("Registering fingerprint at: " + url);
  
  if (!http.begin(client, url)) {
    Serial.println("Failed to begin HTTP request");
    return false;
  }
  
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");

  String postData = "finger_id=" + String(id);
  Serial.println("Post data: " + postData);
  
  int httpCode = http.POST(postData);
  
  if (httpCode > 0) {
    String response = http.getString();
    Serial.println("Response code: " + String(httpCode));
    Serial.println("Response: " + response);
    
    http.end();
    return response.indexOf("registered") != -1;
  } else {
    Serial.println("Error on HTTP request: " + String(httpCode));
    Serial.println("Error: " + http.errorToString(httpCode));
  }
  
  http.end();
  return false;
}

uint8_t getFingerprintEnroll(int id) {
  int p = -1;
  lcd.clear();
  lcd.print("PLACE FINGER");
  
  while (p != FINGERPRINT_OK) {
    p = finger.getImage();
    switch (p) {
      case FINGERPRINT_OK:
        break;
      case FINGERPRINT_NOFINGER:
        break;
      case FINGERPRINT_PACKETRECIEVEERR:
        lcd.clear();
        lcd.print("COMM ERROR");
        delay(1000);
        break;
      case FINGERPRINT_IMAGEFAIL:
        lcd.clear();
        lcd.print("IMAGING ERROR");
        delay(1000);
        break;
      default:
        lcd.clear();
        lcd.print("UNKNOWN ERROR");
        delay(1000);
        break;
    }
  }

  p = finger.image2Tz(1);
  switch (p) {
    case FINGERPRINT_OK:
      break;
    default:
      return p;
  }

  lcd.clear();
  lcd.print("REMOVE FINGER");
  delay(2000);
  p = 0;
  while (p != FINGERPRINT_NOFINGER) {
    p = finger.getImage();
  }

  lcd.clear();
  lcd.print("PLACE SAME");
  lcd.setCursor(0, 1);
  lcd.print("FINGER AGAIN");
  p = -1;
  while (p != FINGERPRINT_OK) {
    p = finger.getImage();
    switch (p) {
      case FINGERPRINT_OK:
        break;
      case FINGERPRINT_NOFINGER:
        break;
      case FINGERPRINT_PACKETRECIEVEERR:
        lcd.clear();
        lcd.print("COMM ERROR");
        delay(1000);
        break;
      case FINGERPRINT_IMAGEFAIL:
        lcd.clear();
        lcd.print("IMAGING ERROR");
        delay(1000);
        break;
      default:
        lcd.clear();
        lcd.print("UNKNOWN ERROR");
        delay(1000);
        break;
    }
  }

  p = finger.image2Tz(2);
  switch (p) {
    case FINGERPRINT_OK:
      break;
    default:
      return p;
  }

  lcd.clear();
  lcd.print("PROCESSING...");
  p = finger.createModel();
  if (p != FINGERPRINT_OK) {
    if (p == FINGERPRINT_ENROLLMISMATCH) {
      lcd.clear();
      lcd.print("PRINTS DIDN'T");
      lcd.setCursor(0, 1);
      lcd.print("MATCH!");
      delay(2000);
    }
    return p;
  }

  p = finger.storeModel(id);
  if (p != FINGERPRINT_OK) {
    return p;
  }

  if (registerFingerprintOnServer(id)) {
    lcd.clear();
    lcd.print("ENROLL SUCCESS!");
    lcd.setCursor(0, 1);
    lcd.print("ID: " + String(id));
  } else {
    lcd.clear();
    lcd.print("SERVER REG FAIL");
  }
  
  delay(2000);
  showMainMenu();
  return p;
}

void showMainMenu() {
  lcd.clear();
  lcd.print("A: PAY  B: REGISTER");
  currentState = PS_MAIN_MENU;
  enteredAmount = "";
  enteredPIN = "";
  enteredID = "";
  currentFingerID = -1;
}

void handleMainMenu() {
  char key = keypad.getKey();
  if (key) {
    if (key == 'A') {
      lcd.clear();
      lcd.print("ENTER AMOUNT");
      lcd.setCursor(0, 1);
      lcd.print("MIN: 500 TZS");
      currentState = PS_WAIT_AMOUNT;
    } else if (key == 'B') {
      lcd.clear();
      lcd.print("ENTER ID THEN #");
      currentState = PS_WAIT_ENROLL_ID;
    }
  }
}

void handleAmountEntry() {
  char key = keypad.getKey();
  
  if (key) {
    if (key == '#') {
      if (enteredAmount.length() > 0) {
        int amount = enteredAmount.toInt();
        if (amount >= 500) {
          lcd.clear();
          lcd.print("AMOUNT: " + enteredAmount);
          lcd.setCursor(0, 1);
          lcd.print("SCAN FINGER...");
          currentState = PS_WAIT_FINGER;
        } else {
          lcd.clear();
          lcd.print("MIN AMOUNT");
          lcd.setCursor(0, 1);
          lcd.print("500 TZS REQUIRED");
          delay(2000);
          lcd.clear();
          lcd.print("ENTER AMOUNT:");
          lcd.setCursor(0, 1);
          lcd.print(enteredAmount);
        }
      }
    } else if (key == '*') {
      if (enteredAmount.length() > 0) {
        enteredAmount = "";
        lcd.setCursor(0, 1);
        lcd.print("                ");
      } else {
        showMainMenu();
      }
    } else if (isdigit(key)) {
      enteredAmount += key;
      lcd.setCursor(0, 1);
      lcd.print(enteredAmount + " TZS");
    }
  }
}

void handleFingerprintScan() {
  int fingerprintID = getFingerprintIDez();
  
  if (fingerprintID >= 0) {
    currentFingerID = fingerprintID;
    lcd.clear();
    lcd.print("VERIFYING...");
    
    if (verifyFingerprintOnServer(fingerprintID)) {
      lcd.clear();
      lcd.print("ENTER PIN:");
      currentState = PS_WAIT_PIN;
    } else {
      lcd.clear();
      lcd.print("FINGER NOT REG");
      lcd.setCursor(0, 1);
      lcd.print("TRY AGAIN");
      delay(2000);
      lcd.clear();
      lcd.print("SCAN FINGER...");
      currentFingerID = -1;
    }
  } else if (fingerprintID != -2) {
    lcd.clear();
    lcd.print("SCAN ERROR");
    lcd.setCursor(0, 1);
    lcd.print("TRY AGAIN");
    delay(1000);
    lcd.clear();
    lcd.print("SCAN FINGER...");
  }
}

void handlePINEntry() {
  char key = keypad.getKey();
  
  if (key) {
    if (key == '#') {
      if (enteredPIN.length() >= 4) {
        currentState = PS_PROCESSING;
        processTransaction();
      } else {
        lcd.clear();
        lcd.print("PIN TOO SHORT");
        lcd.setCursor(0, 1);
        lcd.print("MIN 4 DIGITS");
        delay(2000);
        lcd.clear();
        lcd.print("ENTER PIN:");
      }
    } else if (key == '*') {
      if (enteredPIN.length() > 0) {
        enteredPIN.remove(enteredPIN.length()-1);
        lcd.setCursor(0, 1);
        lcd.print("                ");
        String display;
        for (int i = 0; i < enteredPIN.length(); i++) display += "*";
        lcd.print(display);
      } else {
        lcd.clear();
        lcd.print("SCAN FINGER...");
        currentState = PS_WAIT_FINGER;
      }
    } else if (isdigit(key)) {
      enteredPIN += key;
      lcd.setCursor(0, 1);
      String display;
      for (int i = 0; i < enteredPIN.length(); i++) display += "*";
      lcd.print(display);
    }
  }
}

void processTransaction() {
  lcd.clear();
  lcd.print("PROCESSING...");
  
  if (!verifyPIN(enteredPIN, currentFingerID)) {
    lcd.clear();
    lcd.print("INVALID PIN");
    delay(2000);
    enteredPIN = "";
    currentState = PS_WAIT_PIN;
    lcd.clear();
    lcd.print("ENTER PIN:");
    return;
  }
  
  float balance = checkBalance(currentFingerID);
  float amount = enteredAmount.toFloat();
  
  if (balance < amount) {
    lcd.clear();
    lcd.print("INSUFFICIENT");
    lcd.setCursor(0, 1);
    lcd.print("BALANCE: " + String(balance));
    delay(3000);
    showMainMenu();
    return;
  }
  
  if (processPayment(currentFingerID, amount, enteredPIN)) {
    lcd.clear();
    lcd.print("PAYMENT SUCCESS!");
    lcd.setCursor(0, 1);
    lcd.print("BAL: " + String(balance - amount));
  } else {
    lcd.clear();
    lcd.print("PAYMENT FAILED");
    lcd.setCursor(0, 1);
    lcd.print("TRY AGAIN");
  }
  
  delay(3000);
  showMainMenu();
}

int getFingerprintIDez() {
  uint8_t p = finger.getImage();
  if (p == FINGERPRINT_NOFINGER) return -2;
  if (p != FINGERPRINT_OK) return -1;

  p = finger.image2Tz();
  if (p != FINGERPRINT_OK) return -1;

  p = finger.fingerFastSearch();
  if (p != FINGERPRINT_OK) return -1;

  Serial.print("Found ID #"); Serial.print(finger.fingerID);
  Serial.print(" Confidence: "); Serial.println(finger.confidence);
  return finger.fingerID;
}

bool verifyFingerprintOnServer(int fingerID) {
  if (WiFi.status() != WL_CONNECTED) {
    lcd.clear();
    lcd.print("NO INTERNET");
    delay(1000);
    return false;
  }

  WiFiClientSecure client;
  HTTPClient http;
  client.setInsecure();
  
  //=======================================================================================================================
  //=======================================================================================================================
  //===========================================================VERIFY FINGER PRINT  END POINT============================================================
  //=======================================================================================================================
  //=======================================================================================================================
  //=======================================================================================================================

  String url = "https://" + String(server) + verifyFingerEndpoint;
  Serial.println("Verifying fingerprint at: " + url);
  
  if (!http.begin(client, url)) {
    Serial.println("Failed to begin HTTP request");
    return false;
  }
  
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");

  String postData = "finger_id=" + String(fingerID);
  Serial.println("Post data: " + postData);
  
  int httpCode = http.POST(postData);
  
  if (httpCode > 0) {
    String response = http.getString();
    Serial.println("Response code: " + String(httpCode));
    Serial.println("Response: " + response);
    
    http.end();
    return response.indexOf("verified") != -1;
  } else {
    Serial.println("Error on HTTP request: " + String(httpCode));
    Serial.println("Error: " + http.errorToString(httpCode));
  }
  
  http.end();
  return false;
}

bool verifyPIN(String pin, int fingerID) {
  if (WiFi.status() != WL_CONNECTED) {
    lcd.clear();
    lcd.print("NO INTERNET");
    delay(1000);
    return false;
  }

  WiFiClientSecure client;
  HTTPClient http;
  client.setInsecure();


  //=======================================================================================================================
  //=======================================================================================================================
  //===========================================================VERIFY PIN ENDPOINT============================================================
  //=======================================================================================================================
  //=======================================================================================================================
  //=======================================================================================================================

  String url = "https://" + String(server) + verifyPinEndpoint;
  Serial.println("Verifying PIN at: " + url);
  
  if (!http.begin(client, url)) {
    Serial.println("Failed to begin HTTP request");
    return false;
  }
  
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");

  String postData = "pin=" + pin + "&finger_id=" + String(fingerID);
  Serial.println("Post data: " + postData);
  
  int httpCode = http.POST(postData);
  
  if (httpCode > 0) {
    String response = http.getString();
    Serial.println("Response code: " + String(httpCode));
    Serial.println("Response: " + response);
    
    http.end();
    return response.indexOf("correct") != -1;
  } else {
    Serial.println("Error on HTTP request: " + String(httpCode));
    Serial.println("Error: " + http.errorToString(httpCode));
  }
  
  http.end();
  return false;
}

float checkBalance(int fingerID) {
  if (WiFi.status() != WL_CONNECTED) {
    lcd.clear();
    lcd.print("NO INTERNET");
    delay(1000);
    return -1.0;
  }

  WiFiClientSecure client;
  HTTPClient http;
  client.setInsecure();

  //=======================================================================================================================
  //=======================================================================================================================
  //===========================================================VERIFY BALANCE  ENDPOINT============================================================
  //=======================================================================================================================
  //=======================================================================================================================
  //=======================================================================================================================
  
  String url = "https://" + String(server) + checkBalanceEndpoint;
  Serial.println("Checking balance at: " + url);
  
  if (!http.begin(client, url)) {
    Serial.println("Failed to begin HTTP request");
    return -1.0;
  }
  
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");

  String postData = "finger_id=" + String(fingerID);
  Serial.println("Post data: " + postData);
  
  int httpCode = http.POST(postData);
  
  if (httpCode > 0) {
    String response = http.getString();
    Serial.println("Response code: " + String(httpCode));
    Serial.println("Response: " + response);
    
    http.end();
    return response.toFloat();
  } else {
    Serial.println("Error on HTTP request: " + String(httpCode));
    Serial.println("Error: " + http.errorToString(httpCode));
  }
  
  http.end();
  return -1.0;
}

bool processPayment(int fingerID, float amount, String pin) {
  if (WiFi.status() != WL_CONNECTED) {
    lcd.clear();
    lcd.print("NO INTERNET");
    delay(1000);
    return false;
  }

  WiFiClientSecure client;
  HTTPClient http;
  client.setInsecure();

  //=======================================================================================================================
  //=======================================================================================================================
  //===========================================================VERIFY PAYMENT ENDPOINT============================================================
  //=======================================================================================================================
  //=======================================================================================================================
  //=======================================================================================================================
  
  String url = "https://" + String(server) + processPaymentEndpoint;
  Serial.println("Processing payment at: " + url); 
  
  if (!http.begin(client, url)) {
    Serial.println("Failed to begin HTTP request");
    return false;
  }
  
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");

  String postData = "finger_id=" + String(fingerID) + "&amount=" + String(amount) + "&pin=" + pin;
  Serial.println("Post data: " + postData);
  
  int httpCode = http.POST(postData);
  
  if (httpCode > 0) {
    String response = http.getString();
    Serial.println("Response code: " + String(httpCode));
    Serial.println("Response: " + response);
    
    http.end();
    return response.indexOf("success") != -1;
  } else {
    Serial.println("Error on HTTP request: " + String(httpCode));
    Serial.println("Error: " + http.errorToString(httpCode));
  }
  
  http.end();
  return false;
}

void handleEnrollIDEntry() {
  char key = keypad.getKey();
  
  if (key) {
    if (key == '#') {
      if (enteredID.length() > 0) {
        currentFingerID = enteredID.toInt();
        lcd.clear();
        lcd.print("ID: " + enteredID);
        lcd.setCursor(0, 1);
        lcd.print("SCAN FINGER...");
        currentState = PS_ENROLL_FINGER;
      }
    } else if (key == '*') {
      if (enteredID.length() > 0) {
        enteredID.remove(enteredID.length()-1);
        lcd.setCursor(0, 1);
        lcd.print("                ");
        lcd.print(enteredID);
      } else {
        showMainMenu();
      }
    } else if (isdigit(key)) {
      enteredID += key;
      lcd.setCursor(0, 1);
      lcd.print(enteredID);
    }
  }
}

void enrollFingerprint() {
  int id = currentFingerID;
  if (id == 0) {
    lcd.clear();
    lcd.print("INVALID ID!");
    delay(1000);
    showMainMenu();
    return;
  }

  uint8_t p = getFingerprintEnroll(id);
  if (p == FINGERPRINT_OK) {
    currentState = PS_MAIN_MENU;
  } else {
    lcd.clear();
    lcd.print("ENROLL FAILED");
    lcd.setCursor(0, 1);
    lcd.print("ERROR: " + String(p));
    delay(2000);
    showMainMenu();
  }
}