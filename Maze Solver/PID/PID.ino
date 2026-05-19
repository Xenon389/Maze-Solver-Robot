// ─── PIN DEFINITIONS ─────────────────────────────────────

#define TRIG_FRONT  A2
#define ECHO_FRONT  A3
#define TRIG_LEFT   A0
#define ECHO_LEFT   A1
#define TRIG_RIGHT  A4
#define ECHO_RIGHT  A5

#define ENA   10
#define IN1   9
#define IN2   8

#define ENB   5
#define IN3   7
#define IN4   6

// ─── TUNING CONSTANTS ────────────────────────────────────

#define WALL_DISTANCE      22
#define SAFE_DISTANCE      28
#define SIDE_OPEN_DIST     20

#define SPEED_FORWARD      150
#define SPEED_TURN         130
#define SPEED_REVERSE      150
#define SPEED_SLOW         100


#define LEFT_SPEED_COMP    0.9


#define TURN_90_MS         800
#define REVERSE_STEP_MS    150
#define TURN_180_MS        (TURN_90_MS * 2)  // Exactly 2x the 90° time

// ─── GLOBAL STATE ────────────────────────────────────────

float distFront, distLeft, distRight;

// ─── ULTRASONIC HELPER ───────────────────────────────────

float getDistance(int trigPin, int echoPin) {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  long duration = pulseIn(echoPin, HIGH, 30000);
  if (duration == 0) return 999.0;
  return duration * 0.01723;
}

void readAllSensors() {
  distFront = getDistance(TRIG_FRONT, ECHO_FRONT);
  distLeft  = getDistance(TRIG_LEFT,  ECHO_LEFT);
  distRight = getDistance(TRIG_RIGHT, ECHO_RIGHT);

  Serial.print("F:"); Serial.print(distFront, 1);
  Serial.print(" L:"); Serial.print(distLeft, 1);
  Serial.print(" R:"); Serial.println(distRight, 1);
}

// ─── MOTOR CONTROL ───────────────────────────────────────

// Left motor with speed compensation for straight driving
void motorLeft(int speed, bool forward) {
  int compensated = (int)(abs(speed) * LEFT_SPEED_COMP);
  compensated = constrain(compensated, 0, 255);
  analogWrite(ENA, compensated);
  if (forward) { digitalWrite(IN1, LOW); digitalWrite(IN2, HIGH); }
  else         { digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW); }
}

// Right motor — no compensation, used as reference speed
void motorRight(int speed, bool forward) {
  analogWrite(ENB, abs(speed));
  if (forward) { digitalWrite(IN3, LOW); digitalWrite(IN4, HIGH); }
  else         { digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW); }
}

void stopMotors() {
  analogWrite(ENA, 0);
  analogWrite(ENB, 0);
  digitalWrite(IN1, LOW); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, LOW);
}

// ─── MOVEMENT ACTIONS ────────────────────────────────────

void moveForward(int spd = SPEED_FORWARD) {
  motorLeft(spd, true);
  motorRight(spd, true);
}

void moveBackward(int spd = SPEED_REVERSE) {
  motorLeft(spd, false);
  motorRight(spd, false);
}


void pivotLeft90() {
  // Left motor backward, right motor forward — raw equal PWM
  analogWrite(ENA, SPEED_TURN);
  analogWrite(ENB, SPEED_TURN);
  digitalWrite(IN1, LOW);  digitalWrite(IN2, HIGH); // left backward
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);  // right forward
  delay(TURN_90_MS);
  stopMotors();
  delay(150); // settle
}

void pivotRight90() {
  // Left motor forward, right motor backward — raw equal PWM
  analogWrite(ENA, SPEED_TURN);
  analogWrite(ENB, SPEED_TURN);
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);  // left forward
  digitalWrite(IN3, LOW);  digitalWrite(IN4, HIGH); // right backward
  delay(TURN_90_MS);
  stopMotors();
  delay(150); // settle
}

void pivot180() {
  // Exactly 2x TURN_90_MS for a reliable 180°
  analogWrite(ENA, SPEED_TURN);
  analogWrite(ENB, SPEED_TURN);
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);  // left forward
  digitalWrite(IN3, LOW);  digitalWrite(IN4, HIGH); // right backward
  delay(TURN_180_MS);
  stopMotors();
  delay(150); // settle
}

// ─── DEAD-END HANDLER ────────────────────────────────────


void handleDeadEnd() {
  Serial.println(">> CASE 4: All blocked — reversing...");
  const int MAX_STEPS = 20;

  for (int step = 0; step < MAX_STEPS; step++) {
    moveBackward(SPEED_REVERSE);
    delay(REVERSE_STEP_MS);
    stopMotors();
    delay(80);
    readAllSensors();

    bool leftOpen  = (distLeft  > SIDE_OPEN_DIST);
    bool rightOpen = (distRight > SIDE_OPEN_DIST);

    if (leftOpen && rightOpen) {
      // Both open after reversing — go right (consistent with CASE 1)
      Serial.println(">> Both open after reverse — turning RIGHT");
      pivotRight90();
      return;
    }
    if (rightOpen) {
      Serial.println(">> Right open after reverse — turning RIGHT");
      pivotRight90();
      return;
    }
    if (leftOpen) {
      Serial.println(">> Left open after reverse — turning LEFT");
      pivotLeft90();
      return;
    }

    Serial.print(">> Still blocked, reverse step "); Serial.println(step + 1);
  }

  Serial.println(">> Max steps reached — doing 180°");
  pivot180();
}

void solveMaze() {
  readAllSensors();

  bool frontBlocked = (distFront < WALL_DISTANCE);
  bool leftBlocked  = (distLeft  < WALL_DISTANCE);
  bool rightBlocked = (distRight < WALL_DISTANCE);


  // 1. RIGHT OPEN → turn right
  if (!rightBlocked && distRight > SIDE_OPEN_DIST) {
    Serial.println("RIGHT OPEN → turning RIGHT");
    pivotRight90();
    return;
  }

  // 2. FRONT OPEN → go forward
  if (!frontBlocked) {
    moveForward();
    return;
  }

  // 3. LEFT OPEN → turn left
  if (!leftBlocked) {
    Serial.println("LEFT OPEN → turning LEFT");
    pivotLeft90();
    return;
  }

  // 4. DEAD END → U-turn
  Serial.println("DEAD END → U TURN");
  pivot180();
}

// ─── SETUP ───────────────────────────────────────────────

void setup() {
  Serial.begin(9600);

  pinMode(TRIG_FRONT, OUTPUT); pinMode(ECHO_FRONT, INPUT);
  pinMode(TRIG_LEFT,  OUTPUT); pinMode(ECHO_LEFT,  INPUT);
  pinMode(TRIG_RIGHT, OUTPUT); pinMode(ECHO_RIGHT, INPUT);

  pinMode(ENA, OUTPUT); pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(ENB, OUTPUT); pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);

  stopMotors();

  Serial.println("=== MAZE SOLVER READY — starting in 3s ===");
  delay(3000);
  Serial.println("=== GO ===");
}

// ─── MAIN LOOP ───────────────────────────────────────────

void loop() {
  solveMaze();
  delay(50);
}