#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// Connect GND to breadboard ground, 3v3 to positive; connect all components ground to negative and OLED VCC to positive
// Wiring: Jump button to P4, Duck button to P16, Buzzer to P25, SCL to P22, SDA to P21

// Component pin configuration
const int btnJump = 4;
const int btnDuck = 16;
const int buzzerPin = 25; // Connected to Active Buzzer

// Game state management
enum GameState { MENU, CHICKEN, PLAYING, GAMEOVER };
GameState currentState = MENU;

// Character (Dino) configuration
const float GROUND_Y = 56; 
float playerX = 15;
float playerY = GROUND_Y;
float playerVY = 0;        
bool isJumping = false;
bool isDucking = false;

const int DINO_WIDTH = 12; 
int dinoHeight = 16;       

// Jumping physics
const float GRAVITY = 0.70;        
const float JUMP_FORCE = -6.4;    

// Obstacle configuration
float obstacleX = 128;
float obstacleY = 56;
int obstacleWidth = 8;
int obstacleHeight = 10;
bool isHighObstacle = false; 

// Speed and time management
unsigned long lastUpdate = 0;
float gameSpeed = 3.5;         
const float MAX_SPEED = 8.0;   
const float ACCELERATION = 0.0003; 
int score = 0;

// Store last two scores
int lastScore1 = -1; 
int lastScore2 = -1; 

// Buzzer timing management
unsigned long buzzerStopTime = 0;
bool isBuzzerWailing = false;

void setup() {
  pinMode(btnJump, INPUT_PULLUP);
  pinMode(btnDuck, INPUT_PULLUP);
  pinMode(buzzerPin, OUTPUT);
  digitalWrite(buzzerPin, LOW); // Turn off buzzer initially
  
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    for(;;); 
  }
  display.clearDisplay();
  display.setTextColor(WHITE);
  lastUpdate = millis();
}

void loop() {
  unsigned long now = millis();

  // Automatically turn off buzzer after 5 seconds
  if (isBuzzerWailing && now >= buzzerStopTime) {
    digitalWrite(buzzerPin, LOW);
    isBuzzerWailing = false;
  }

  if (now - lastUpdate < 16) return; 
  lastUpdate = now;

  bool jumpPressed = (digitalRead(btnJump) == LOW);
  bool duckPressed = (digitalRead(btnDuck) == LOW);

  switch (currentState) {
    case MENU:
      drawMenu();
      if (jumpPressed) {
        resetGame();
        currentState = PLAYING;
        delay(200); 
      } else if (duckPressed) {
        currentState = CHICKEN; 
        delay(200);
      }
      break;

    case CHICKEN:
      drawChickenMenu();
      if (jumpPressed) {
        currentState = MENU; 
        delay(200);
      } else if (duckPressed) {
        // Clear screen and wait for jump button to return to menu
        display.clearDisplay();
        display.display();
        while(digitalRead(btnJump) == HIGH) {
          // Wait for jump button to be pressed to wake up
        }
        currentState = MENU;
        delay(200);
      }
      break;

    case PLAYING:
      updateGame(jumpPressed, duckPressed);
      drawGame();
      break;

    case GAMEOVER:
      drawGameOver();
      
      // OPTIMIZATION: Check for button input to exit game over screen
      if (jumpPressed || duckPressed) {
        if (isBuzzerWailing) {
          digitalWrite(buzzerPin, LOW); // Stop buzzer immediately
          isBuzzerWailing = false;
        }
        
        if (jumpPressed) {
          resetGame();
          currentState = PLAYING;
        } else {
          currentState = MENU;
        }
        delay(200); // Debounce
      }
      break;
  }
}

void resetGame() {
  playerY = GROUND_Y;
  playerVY = 0;
  isJumping = false;
  isDucking = false;
  dinoHeight = 16;
  
  obstacleX = 128;
  gameSpeed = 3.5;
  score = 0;
  generateObstacle();
}

void generateObstacle() {
  obstacleX = 128;
  isHighObstacle = (random(0, 2) == 1); 
  
  if (isHighObstacle) {
    obstacleY = GROUND_Y - 9;  
    obstacleWidth = 8;
    obstacleHeight = 22;        
  } else {
    obstacleY = GROUND_Y;
    obstacleWidth = 7;
    obstacleHeight = 13;        
  }
}

void updateGame(bool jumpPressed, bool duckPressed) {
  if (gameSpeed < MAX_SPEED) {
    gameSpeed += ACCELERATION;
  }

  if (duckPressed && !isJumping) {
    isDucking = true;
    dinoHeight = 7; 
  } else {
    isDucking = false;
    dinoHeight = 16; 
  }

  if (jumpPressed && !isJumping && !isDucking) {
    playerVY = JUMP_FORCE;
    isJumping = true;
  }

  if (isJumping) {
    playerY += playerVY;
    playerVY += GRAVITY;

    if (playerY >= GROUND_Y) {
      playerY = GROUND_Y;
      playerVY = 0;
      isJumping = false;
    }
  }

  obstacleX -= gameSpeed;
  if (obstacleX + obstacleWidth < 0) {
    score++; 
    
    // Short 15ms beep when scoring
    digitalWrite(buzzerPin, HIGH);
    delay(15);
    digitalWrite(buzzerPin, LOW);

    generateObstacle();
  }

  // AABB Collision detection
  float dinoTop = playerY - dinoHeight;
  float dinoBottom = playerY;
  float dinoLeft = playerX;
  float dinoRight = playerX + DINO_WIDTH;

  float obsTop = obstacleY - obstacleHeight;
  float obsBottom = obstacleY;
  float obsLeft = obstacleX;
  float obsRight = obstacleX + obstacleWidth;

  if (dinoRight > obsLeft && dinoLeft < obsRight && dinoBottom > obsTop && dinoTop < obsBottom) {
    lastScore1 = lastScore2; 
    lastScore2 = score;      
    
    // Activate continuous buzzer, set stop time for 5000ms
    digitalWrite(buzzerPin, HIGH);
    buzzerStopTime = millis() + 5000;
    isBuzzerWailing = true;

    currentState = GAMEOVER; 
  }
}

void drawMenu() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(15, 10);
  display.print("T-REX RUNNER ESP32");
  
  display.setCursor(15, 35);
  display.print("[JUMP] TO PLAY");
  display.setCursor(15, 45);
  display.print("[DUCK] TO EXIT");
  
  display.drawFastHLine(0, GROUND_Y, 128, WHITE);
  display.fillRect(15, GROUND_Y - 16, 12, 16, WHITE);
  
  display.display();
}

void drawChickenMenu() {
  display.clearDisplay();
  display.setTextSize(1);
  
  display.setCursor(5, 5);
  display.print("Press Right");
  display.setCursor(5, 15);
  display.print("if you are too");
  display.setCursor(5, 25);
  display.print("scared to play!!!");

  display.setCursor(5, 42);
  display.print("Jump: Back to menu");
  display.setCursor(5, 52);
  display.print("Duck: SCREEN OFF");
  
  display.display();
}

void drawGame() {
  display.clearDisplay();
  display.drawFastHLine(0, GROUND_Y, 128, WHITE);
  
  display.fillRect((int)playerX, (int)(playerY - dinoHeight), DINO_WIDTH, dinoHeight, WHITE);
  display.fillRect((int)obstacleX, (int)(obstacleY - obstacleHeight), obstacleWidth, obstacleHeight, WHITE);

  display.setTextSize(1);
  display.setCursor(95, 2);
  display.print(score);
  display.display();
}

void drawGameOver() {
  display.clearDisplay();
  
  display.setTextSize(2);
  display.setCursor(10, 2);
  display.print("GAME OVER");

  display.setTextSize(1);
  display.setCursor(5, 22);
  display.print("SCORE: ");
  display.print(score);

  if (lastScore1 != -1) {
    display.setCursor(5, 34);
    if (lastScore2 < lastScore1) {
      display.print("You got worse!");
    } else if (lastScore2 > lastScore1) {
      display.print("Well played!");
    } else {
      display.print("Same performance");
    }
  }

  display.setCursor(5, 46);
  display.print("Jump: Play again");
  display.setCursor(5, 55);
  display.print("Duck: Main menu");

  display.display();
}
