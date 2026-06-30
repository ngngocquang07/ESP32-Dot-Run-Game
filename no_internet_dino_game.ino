#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// cắm GND vào bên âm và cắm 3v3 vào bên dương breadboard; cắm tất cả bên âm của các appliances vào bên âm và VCC OLED bên dương
// cắm dương: nút nhảy ở P4, nút cúi ở P16, buzzer reo ở P25, SCL P22 và SDA P21

// Cấu hình chân linh kiện
const int btnJump = 4;
const int btnDuck = 16;
const int buzzerPin = 25; // Chân kết nối Buzzer chủ động (Active Buzzer)

// Quản lý trạng thái Game
enum GameState { MENU, CHICKEN, PLAYING, GAMEOVER };
GameState currentState = MENU;

// Cấu hình Nhân vật (Khủng long)
const float GROUND_Y = 56; 
float playerX = 15;
float playerY = GROUND_Y;
float playerVY = 0;       
bool isJumping = false;
bool isDucking = false;

const int DINO_WIDTH = 12; 
int dinoHeight = 16;       

// Cấu hình vật lý nhảy
const float GRAVITY = 0.70;       
const float JUMP_FORCE = -6.4;    

// Cấu hình Chướng ngại vật
float obstacleX = 128;
float obstacleY = 56;
int obstacleWidth = 8;
int obstacleHeight = 10;
bool isHighObstacle = false; 

// Quản lý tốc độ và thời gian
unsigned long lastUpdate = 0;
float gameSpeed = 3.5;          
const float MAX_SPEED = 8.0;    
const float ACCELERATION = 0.0003; 
int score = 0;

// Lưu điểm 2 lần chơi gần nhất
int lastScore1 = -1; 
int lastScore2 = -1; 

// Quản lý thời gian kêu của Buzzer khi thua
unsigned long buzzerStopTime = 0;
bool isBuzzerWailing = false;

void setup() {
  pinMode(btnJump, INPUT_PULLUP);
  pinMode(btnDuck, INPUT_PULLUP);
  pinMode(buzzerPin, OUTPUT);
  digitalWrite(buzzerPin, LOW); // Tắt buzzer ban đầu
  
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    for(;;); 
  }
  display.clearDisplay();
  display.setTextColor(WHITE);
  lastUpdate = millis();
}

void loop() {
  unsigned long now = millis();

  // Xử lý tự động tắt Buzzer khi hết 5 giây (nếu người chơi để im không bấm gì)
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
        // Tắt màn hình hoàn toàn
        display.clearDisplay();
        display.display();
        while(true) {
          // Khóa máy, muốn bật lại phải nhấn nút Reset (EN) trên ESP32
        }
      }
      break;

    case PLAYING:
      updateGame(jumpPressed, duckPressed);
      drawGame();
      break;

    case GAMEOVER:
      drawGameOver();
      
      // TỐI ƯU: Nếu đang ở màn hình thua mà người chơi bấm bất kỳ nút nào...
      if (jumpPressed || duckPressed) {
        if (isBuzzerWailing) {
          digitalWrite(buzzerPin, LOW); // NGẮT CÒI LẬP TỨC TẠI ĐÂY
          isBuzzerWailing = false;
        }
        
        if (jumpPressed) {
          resetGame();
          currentState = PLAYING;
        } else {
          currentState = MENU;
        }
        delay(200); // Chống dính nút khi chuyển cảnh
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
    
    // Tiếng còi bíp ngắn 15ms khi ghi điểm thành công
    digitalWrite(buzzerPin, HIGH);
    delay(15);
    digitalWrite(buzzerPin, LOW);

    generateObstacle();
  }

  // Kiểm tra va chạm hộp (AABB)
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
    
    // Kích hoạt còi kêu liên tục, đặt đích ngắt còi sau 5000ms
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
  display.print("[NUT NHAY] DE CHOI");
  display.setCursor(15, 45);
  display.print("[NUT CUI]  THOAT");
  
  display.drawFastHLine(0, GROUND_Y, 128, WHITE);
  display.fillRect(15, GROUND_Y - 16, 12, 16, WHITE);
  
  display.display();
}

void drawChickenMenu() {
  display.clearDisplay();
  display.setTextSize(1);
  
  display.setCursor(5, 5);
  display.print("bam ben phai");
  display.setCursor(5, 15);
  display.print("neu m ko dam choi nx");
  display.setCursor(5, 25);
  display.print("con ga !!!");

  display.setCursor(5, 42);
  display.print("Nhay : Quay lai menu");
  display.setCursor(5, 52);
  display.print("Cui  : TAT MAN HINH");
  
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
  display.print("DIEM: ");
  display.print(score);

  if (lastScore1 != -1) {
    display.setCursor(5, 34);
    if (lastScore2 < lastScore1) {
      display.print("may ngu vailon");
    } else if (lastScore2 > lastScore1) {
      display.print("hay lam con trai");
    } else {
      display.print("Giu nguyen phong do");
    }
  }

  display.setCursor(5, 46);
  display.print("Nhay : Choi lai");
  display.setCursor(5, 55);
  display.print("Cui  : Menu chinh");

  display.display();
}
