#include <Keypad.h>
#include <LiquidCrystal.h>
#include <Servo.h>
#include <EEPROM.h>

// pins (unchanged)
const int RS = 12, EN = 11, D4 = A0, D5 = A1, D6 = A2, D7 = A3;
LiquidCrystal lcd(RS, EN, D4, D5, D6, D7);
Servo lockServo;
const int SERVO_PIN = 10;

// keypad
const byte ROWS = 4, COLS = 4;
char keys[ROWS][COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};
byte rowPins[ROWS] = {2,3,4,5};
byte colPins[COLS] = {6,7,8,9};
Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

// EEPROM layout
const int ADDR_LEN = 0, ADDR_PWD = 1, MAX_PWD = 8, ADDR_MASK = 20;

// State
String inputStr = "";
String storedPwd = "";
bool masked = true;
unsigned long lastSeed = 0;

// EEPROM Password Saver
void savePwd(const String &p){
  byte n = p.length();
  if (n>MAX_PWD) n = MAX_PWD;
  EEPROM.update(ADDR_LEN, n);
  for (int i=0;i<MAX_PWD;i++) EEPROM.update(ADDR_PWD+i, i<n ? p[i] : 0);
}
String loadPwd(){
  byte n = EEPROM.read(ADDR_LEN);
  if (n==0xFF || n==0 || n>MAX_PWD) return "1234";
  String s="";
  for (int i=0;i<n;i++){
    char c = (char)EEPROM.read(ADDR_PWD+i);
    if (!c) break;
    s += c;
  }
  return s.length()?s:"1234";
}
void saveMask(bool m){ EEPROM.update(ADDR_MASK, m?1:0); }
bool loadMask(){ byte b = EEPROM.read(ADDR_MASK); if (b==0xFF) return true; return b!=0; }

// UI 
void showMain(){
  lcd.clear();
  lcd.setCursor(0,0); lcd.print("A:Password B:OTP");
  lcd.setCursor(0,1); lcd.print("C:Setup  D:Home");
}
void showPrompt(const char *line){ lcd.clear(); lcd.setCursor(0,0); lcd.print(line); inputStr=""; lcd.setCursor(0,1); }
void drawInput(){
  lcd.setCursor(0,1);
  if (masked){
    for (int i=0;i<inputStr.length() && i<16;i++) lcd.print('*');
    for (int k=inputStr.length(); k<16; k++) lcd.print(' ');
  } else {
    lcd.print(inputStr);
    for (int k=inputStr.length(); k<16; k++) lcd.print(' ');
  }
}
String genOTP(int d=4){
  if (millis()-lastSeed>5000){ randomSeed(analogRead(A5)^millis()); lastSeed=millis(); }
  String o=""; for (int i=0;i<d;i++) o += char('0'+random(0,10));
  return o;
}
void unlock(){ lockServo.write(90); delay(3000); lockServo.write(0); }

// flows
bool changePassword(){
  showPrompt("Enter current:");
  drawInput();
  while (true){
    char k = keypad.getKey();
    if (!k) continue;
    if (k>='0' && k<='9'){ if (inputStr.length()<MAX_PWD) inputStr += k; drawInput(); }
    else if (k=='*'){ if (inputStr.length()) inputStr.remove(inputStr.length()-1); drawInput(); }
    else if (k=='#'){ if (inputStr==storedPwd) break; lcd.clear(); lcd.print("Wrong current!"); delay(1200); return false; }
    else if (k=='D') return false;
  }

  showPrompt("New password:");
  drawInput();
  String first="";
  while (true){
    char k = keypad.getKey();
    if (!k) continue;
    if (k>='0' && k<='9'){ if (inputStr.length()<MAX_PWD) inputStr += k; drawInput(); }
    else if (k=='*'){ if (inputStr.length()) inputStr.remove(inputStr.length()-1); drawInput(); }
    else if (k=='#'){
      if (inputStr.length()<1){ lcd.clear(); lcd.print("Too short"); delay(1000); showPrompt("New password:"); continue; }
      first = inputStr; break;
    } else if (k=='D') return false;
  }

  showPrompt("Confirm new:");
  drawInput();
  while (true){
    char k = keypad.getKey();
    if (!k) continue;
    if (k>='0' && k<='9'){ if (inputStr.length()<MAX_PWD) inputStr += k; drawInput(); }
    else if (k=='*'){ if (inputStr.length()) inputStr.remove(inputStr.length()-1); drawInput(); }
    else if (k=='#'){
      if (inputStr==first){ storedPwd = first; savePwd(storedPwd); lcd.clear(); lcd.print("Password saved"); delay(1200); return true; }
      lcd.clear(); lcd.print("Mismatch"); delay(1200); return false;
    } else if (k=='D') return false;
  }
}

//  setup
void setup(){
  Serial.begin(9600);
  lcd.begin(16,2);
  lockServo.attach(SERVO_PIN);
  lockServo.write(0);
  storedPwd = loadPwd();
  masked = loadMask();
  showMain();
}

void loop(){
  char k = keypad.getKey();
  if (!k) return;

  if (k=='A'){              // Password
    showPrompt("Enter Password:");
    drawInput();
    while (true){
      char kk = keypad.getKey();
      if (!kk) continue;
      if (kk>='0' && kk<='9'){ if (inputStr.length()<MAX_PWD) inputStr += kk; drawInput(); }
      else if (kk=='*'){ if (inputStr.length()) inputStr.remove(inputStr.length()-1); drawInput(); }
      else if (kk=='#'){
        if (inputStr==storedPwd){ lcd.clear(); lcd.print("Unlocked!"); unlock(); showMain(); inputStr=""; break; }
        lcd.clear(); lcd.print("Wrong Password"); delay(1000); showPrompt("Enter Password:"); continue;
      } else if (kk=='D'){ showMain(); inputStr=""; break; }
    }

  } else if (k=='B'){      // OTP
    lcd.clear(); lcd.setCursor(0,0); lcd.print("Sending OTP...");
    String otp = genOTP(4);
    Serial.print("Your OTP: "); Serial.println(otp);
    lcd.setCursor(0,1); lcd.print("OTP sent"); delay(700);
    showPrompt("Enter OTP:");
    drawInput();
    while (true){
      char kk = keypad.getKey();
      if (!kk) continue;
      if (kk>='0' && kk<='9'){ if (inputStr.length()<8) inputStr += kk; drawInput(); }
      else if (kk=='*'){ if (inputStr.length()) inputStr.remove(inputStr.length()-1); drawInput(); }
      else if (kk=='#'){
        if (inputStr==otp){ lcd.clear(); lcd.print("OTP OK -Unlocked"); unlock(); showMain(); inputStr=""; break; }
        lcd.clear(); lcd.print("Wrong OTP"); delay(1000); showPrompt("Enter OTP:"); continue;
      } else if (kk=='D'){ showMain(); inputStr=""; break; }
    }

  } else if (k=='C'){      // Settings
    lcd.clear(); lcd.setCursor(0,0); lcd.print("1:Change Pwd");
    lcd.setCursor(0,1); lcd.print("2:Masked:"); lcd.print(masked?"On ":"Off");
    while (true){
      char kk = keypad.getKey();
      if (!kk) continue;
      if (kk=='1'){ changePassword(); lcd.clear(); lcd.setCursor(0,0); lcd.print("1:Change Pwd"); lcd.setCursor(0,1); lcd.print("2:Masked:"); lcd.print(masked?"On ":"Off"); }
      else if (kk=='2'){ masked = !masked; saveMask(masked); lcd.clear(); lcd.print("Masked is now:"); lcd.setCursor(0,1); lcd.print(masked?"ON ":"OFF"); delay(1000); lcd.clear(); lcd.setCursor(0,0); lcd.print("1:Change Pwd"); lcd.setCursor(0,1); lcd.print("2:Masked:"); lcd.print(masked?"On ":"Off"); }
      else if (kk=='D'){ showMain(); break; }
    }

  } else if (k=='D'){ showMain(); }
}
