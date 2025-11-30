#include <ESP32PWM.h>
#include <ESP32Servo.h>
#include <IRremote.h>
#include <ultrasonic.h>
#include <vehicle.h>

#include "InputManager.h"

#define RIGHT_LED_PIN           2
#define IR_PIN                  4
#define LEFT_LED_PIN            12
#define ULTRA_SONIC_TRIGGER_PIN 13
#define ULTRA_SONIC_ECHO_PIN    14
#define SERVO_PIN               25
#define BUZZER_PIN              33
#define LEFT_LINE_SENSOR        35
#define MIDDLE_LINE_SENSOR      36
#define RIGHT_LINE_SENSOR       39

#define COMMAND_TIMEOUT         100
#define SPEED                   255

#define IR_KEY_UP               0xB946FF00
#define IR_KEY_DOWN             0xEA15FF00
#define IR_KEY_LEFT             0xBB44FF00
#define IR_KEY_RIGHT            0xBC43FF00
#define IR_KEY_OK               0xBF40FF00

#define IR_KEY_1                0xE916FF00
#define IR_KEY_2                0xE619FF00
#define IR_KEY_3                0xF20DFF00
#define IR_KEY_4                0xF30CFF00
#define IR_KEY_5                0xE718FF00
#define IR_KEY_6                0xA15EFF00
#define IR_KEY_7                0xF708FF00
#define IR_KEY_8                0xE31CFF00
#define IR_KEY_9                0xA55AFF00
#define IR_KEY_0                0xAD52FF00
#define IR_KEY_STAR             0xBD42FF00
#define IR_KEY_HASH             0xB54AFF00

#define HOLD_TIME               1000  // 1 Second
#define SPEED                   255
#define EDGE_THRESHOLD          850

InputManager inputManager;
vehicle drive;
ultrasonic us;
Servo servo;

bool isMoving = false;
bool isActive = false;
bool isAutoOnPilot = false;
int servoAngle = 0;
int baseLeft, baseMid, baseRight;

void setup() {
  Serial.begin(115200);

  pinMode(LEFT_LED_PIN, OUTPUT);
  pinMode(RIGHT_LED_PIN, OUTPUT);

  pinMode(LEFT_LINE_SENSOR, INPUT);
  pinMode(MIDDLE_LINE_SENSOR, INPUT);
  pinMode(RIGHT_LINE_SENSOR, INPUT);

  servo.attach(SERVO_PIN);

  drive.Init();
  us.Init(ULTRA_SONIC_TRIGGER_PIN, ULTRA_SONIC_ECHO_PIN);
  inputManager.begin(IR_PIN);

  inputManager.registerKey("UP", IR_KEY_UP);
  inputManager.registerKey("DOWN", IR_KEY_DOWN);
  inputManager.registerKey("LEFT", IR_KEY_LEFT);
  inputManager.registerKey("RIGHT", IR_KEY_RIGHT);
  inputManager.registerKey("OK", IR_KEY_OK);

  inputManager.registerKey("1", IR_KEY_1);
  inputManager.registerKey("2", IR_KEY_2);
  inputManager.registerKey("3", IR_KEY_3);
  inputManager.registerKey("4", IR_KEY_4);
  inputManager.registerKey("5", IR_KEY_5);
  inputManager.registerKey("6", IR_KEY_6);
  inputManager.registerKey("7", IR_KEY_7);
  inputManager.registerKey("8", IR_KEY_8);
  inputManager.registerKey("9", IR_KEY_9);
  inputManager.registerKey("0", IR_KEY_0);

  inputManager.registerKey("*", IR_KEY_STAR);
  inputManager.registerKey("#", IR_KEY_HASH);

  inputManager.setHoldThreshold(500);
  inputManager.setRepeatInterval(150);
  inputManager.setReleaseTimeout(300);

  servo.write(90);
  servoAngle = 90;

  calibrateLineSensors();
}

void loop() {
  inputManager.update();

  if (inputManager.getActiveKeyCount() == 0 && isMoving) {
    Serial.println("Stopping");
    drive.Move(Stop, 0);
    isMoving = false;
  }

  if (inputManager.isKeyHeld("0")) {
    if (isActive) {
      stopMachine();
      noTone(BUZZER_PIN);
    } else {
      startMachine();
    }
  }

  if (inputManager.isKeyPressed("2") && inputManager.isKeyPressed("5")) {
    Serial.println("Ye! combo!!");
  }

  if (!isActive) return;

  if (inputManager.isKeyHeld("5")) {
    digitalWrite(LEFT_LED_PIN, LOW);
    digitalWrite(RIGHT_LED_PIN, LOW);
    playTone(1000, 120);

    digitalWrite(LEFT_LED_PIN, HIGH);
    digitalWrite(RIGHT_LED_PIN, HIGH);
    playTone(500, 120);

    digitalWrite(LEFT_LED_PIN, LOW);
    digitalWrite(RIGHT_LED_PIN, LOW);
    playTone(1000, 120);

    noTone(BUZZER_PIN);
    digitalWrite(LEFT_LED_PIN, HIGH);
    digitalWrite(RIGHT_LED_PIN, HIGH);

    isAutoOnPilot = !isAutoOnPilot;
    drive.Move(Stop, 0);
  }

  if (isAutoOnPilot) {
    autoPilot();
  } else {
    handleMovement();
  }

  delay(50);
}

void startMachine() {
  playTone(400, 120);
  playTone(700, 120);
  playTone(1000, 120);

  noTone(BUZZER_PIN);

  digitalWrite(LEFT_LED_PIN, HIGH);
  digitalWrite(RIGHT_LED_PIN, HIGH);

  isActive = true;
}

void stopMachine() {
  playTone(600, 120);
  playTone(200, 120);

  noTone(BUZZER_PIN);

  digitalWrite(LEFT_LED_PIN, LOW);
  digitalWrite(RIGHT_LED_PIN, LOW);
  isActive = false;
}

void handleMovement() {
  if (inputManager.isKeyDown("UP")) {
    Serial.println("Moving Forward");
    drive.Move(Forward, SPEED);
    isMoving = true;
  } else if (inputManager.isKeyDown("DOWN")) {
    Serial.println("Moving Backward");
    drive.Move(Backward, SPEED);
    isMoving = true;
  } else if (inputManager.isKeyDown("LEFT")) {
    Serial.println("Turing Left");
    drive.Move(Contrarotate, SPEED);
    isMoving = true;
  } else if (inputManager.isKeyDown("RIGHT")) {
    Serial.println("Turning Right");
    drive.Move(Clockwise, SPEED);
    isMoving = true;
  } else if (inputManager.isKeyDown("1")) {
    Serial.println("Moving Left");
    drive.Move(Move_Left, SPEED);
    isMoving = true;
  } else if (inputManager.isKeyDown("3")) {
    Serial.println("Moving Right");
    drive.Move(Move_Right, SPEED);
    isMoving = true;
  } else if (inputManager.isKeyDown("7")) {
    servo.write(140);
  } else if (inputManager.isKeyDown("8")) {
    servo.write(90);
  } else if (inputManager.isKeyDown("9")) {
    servo.write(40);
  }
}

void playTone(int freq, int ms) {
  tone(BUZZER_PIN, freq);
  delay(ms);
}

void autoPilot() {
  servo.write(90);
  int distance = readDistance();

  if (isCliffDetected()) {
    Serial.println("Cliff detected");
  } else {
    Serial.println("Not Cliff detected");
  }

  if (distance < 40) {
    drive.Move(Stop, 0);

    servo.write(140);
    delay(500);
    int leftDistance = readDistance();

    servo.write(40);
    delay(500);
    int rightDistance = readDistance();

    servo.write(90);

    if (leftDistance < 25 || rightDistance < 25) {
      drive.Move(Backward, SPEED);
      delay(1500);

      drive.Move(Stop, 0);
      delay(200);
    }

    servo.write(140);
    delay(500);
    leftDistance = readDistance();

    servo.write(40);
    delay(500);
    rightDistance = readDistance();

    servo.write(90);

    if (leftDistance > rightDistance) {
      drive.Move(Contrarotate, SPEED);
      delay(400);
    } else {
      drive.Move(Clockwise, SPEED);
      delay(400);
    }
  } else {
    drive.Move(Forward, SPEED);
    delay(250);
  }
}

int readDistance() {
  delay(60);
  return us.Ranging();
}

bool isCliffDetected() {
  static int lastL = 0, lastM = 0, lastR = 0;

  int L = analogRead(LEFT_LINE_SENSOR);
  int M = analogRead(MIDDLE_LINE_SENSOR);
  int R = analogRead(RIGHT_LINE_SENSOR);

  Serial.printf("L = %d, M = %d, R = %d\n", L, M, R);

  if (L >= 4095 || M >= 4095 || R >= 4095) return false;

  const int cliffDelta = 700;

  bool cliff = (L - lastL > cliffDelta) || (M - lastM > cliffDelta) ||
               (R - lastR > cliffDelta);

  lastL = L;
  lastM = M;
  lastR = R;

  Serial.printf("CLIFF = %s\n", cliff ? "true" : "false");

  return cliff;
}

void calibrateLineSensors() {
  long sumL = 0, sumM = 0, sumR = 0;
  for (int i = 0; i < 20; i++) {
    sumL += analogRead(LEFT_LINE_SENSOR);
    sumM += analogRead(MIDDLE_LINE_SENSOR);
    sumR += analogRead(RIGHT_LINE_SENSOR);
    delay(30);
  }
  baseLeft = sumL / 20;
  baseMid = sumM / 20;
  baseRight = sumR / 20;

  Serial.printf("Base L:%d M:%d R:%d\n", baseLeft, baseMid, baseRight);
}
