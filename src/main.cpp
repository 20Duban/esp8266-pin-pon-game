#include <Arduino.h>

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#include <ESP8266WiFi.h>
#include <espnow.h>


#define ANCHO  128
#define ALTO  64

#define SDA_PIN D2
#define SCL_PIN D1

Adafruit_SSD1306 oled(ANCHO, ALTO, &Wire, -1);

uint8_t peer_server[] = {0xE0, 0x98, 0x06, 0x91, 0xBA, 0x74}; // MAC SERVER: e0:98:06:91:ba:74
uint8_t peer_client[] = {0x68, 0xC6, 0x3A, 0xFC, 0x13, 0x4A}; // MAC CLIENT: 68:c6:3a:fc:13:4a

typedef struct GameState {
  int pad_1_x;
  int pad_1_y;
  int pad_2_x;
  int pad_2_y;
  int ball_x;
  int ball_y;
  int score_1;
  int score_2;
} GameState;


int HEIGHT;
int WIDTH;

byte led = D7;
byte button_up = D5;
byte button_down = D6;

int radio = 2;
int ball_x = oled.width()/2;
int ball_y = oled.height()/2;

int pad_1_x = 0;
int pad_1_y = ball_y;

int pad_2_x = oled.width()-4;
int pad_2_y = ball_y;

int vel_ball_x = 2;
int vel_ball_y = 2;

int pad_w = 4;
int pad_h = 16;
int vel_pad = 2;

int scor_1 = 0;
int scor_2 = 0;

bool is_server = false;
uint8_t* peer = is_server? peer_client: peer_server;

void recev_data(u8* mac, u8* data, u8 len){
  GameState remote_game_state;
  memcpy(&remote_game_state, data, sizeof(remote_game_state));

  if(is_server){
    pad_2_x = remote_game_state.pad_2_x;
    pad_2_y = remote_game_state.pad_2_y;
    // scor_2 = remote_game_state.score_2;
  }
  else{
    pad_1_x = remote_game_state.pad_1_x;
    pad_1_y = remote_game_state.pad_1_y;

    scor_1 = remote_game_state.score_1;
    scor_2 = remote_game_state.score_2;

    ball_x = remote_game_state.ball_x;
    ball_y = remote_game_state.ball_y;
  }

}

// Deuda tecnica
bool colisionPelotaRect(
  const int& cx,
  const int& cy,
  const int& r,
  const int& rx,
  const int& ry,
  const int& rw,
  const int& rh
){
  int nearestX = constrain(cx, rx, rx + rw);
  int nearestY = constrain(cy, ry, ry + rh);
  int dx = cx - nearestX;
  int dy = cy - nearestY;
  
  return (dx * dx + dy * dy) <= (r * r);
}

void draw_scores(Adafruit_SSD1306& oled, const int& scor_1, const int& scor_2){
  oled.setCursor(WIDTH/4,2);
  oled.setTextSize(1);
  oled.setTextColor(WHITE);
  oled.print(scor_1);

  oled.setCursor((WIDTH/4)*3,2);
  oled.print(scor_2);
}

void button_down_pressed(){
  if(digitalRead(button_down) == LOW){

    if(is_server){
      if(pad_1_y < (HEIGHT - 12)){
        pad_1_y += vel_pad;
      }
    }

    if(!is_server){
      if(pad_2_y < (HEIGHT - 12)){
        pad_2_y += vel_pad;
      }
    }

    while(digitalRead(button_down) == HIGH){
      delay(1);
    }
  }
}

void button_up_pressed(){
  if(digitalRead(button_up) == LOW){

    if(is_server){
      if(pad_1_y >= 0){
        pad_1_y -= vel_pad;
      }
    }

    if(!is_server){
      if(pad_2_y >= 0){
        pad_2_y -= vel_pad;
      }
    }
    
    while(digitalRead(button_up) == HIGH){
      delay(1);
    }
  }
}

void setup(){

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  Serial.begin(511200);


  Wire.begin(SDA_PIN, SCL_PIN);
  oled.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  
  WIDTH = oled.width();
  HEIGHT = oled.height();

  pinMode(led, OUTPUT);

  pinMode(button_up, INPUT_PULLUP);
  pinMode(button_down, INPUT_PULLUP);
  

  if(esp_now_init() != 0){
    Serial.println("Error Al Iniciar ESP-NOW");
    return;
  }

  esp_now_set_self_role(ESP_NOW_ROLE_COMBO);
  esp_now_register_recv_cb(recev_data);

  // AGREGAR PEER
  esp_now_add_peer(peer, ESP_NOW_ROLE_COMBO, 1, NULL, 0);
}

void loop() {

  button_up_pressed();
  button_down_pressed();

  if(is_server){
    ball_x += vel_ball_x;
    ball_y += vel_ball_y;

    if(ball_x >= (WIDTH - radio) || ball_x <= radio){
      vel_ball_x = abs(vel_ball_x);
      scor_1 = 0;
      scor_2 = 0;
  
      ball_x = WIDTH/2;
      ball_y = HEIGHT/2;
  
    }
  
    if(ball_y <= radio || ball_y >= (HEIGHT - radio)){
      vel_ball_y *= -1;
    }
  
    if(colisionPelotaRect(ball_x, ball_y, radio, pad_1_x, pad_1_y, pad_w, pad_h)){
      scor_1++;
      vel_ball_x *= -1;
      while(colisionPelotaRect(ball_x, ball_y, radio, pad_1_x, pad_1_y, pad_w, pad_h)){
        ball_x += 1;
      }
    }
    else if(colisionPelotaRect(ball_x, ball_y, radio, pad_2_x, pad_2_y, pad_w, pad_h)){
      scor_2++;
      vel_ball_x *= -1;
      while(colisionPelotaRect(ball_x, ball_y, radio, pad_2_x, pad_2_y, pad_w, pad_h)){
        ball_x -= 1;
      }
    }

  }

  GameState game_state{
    pad_1_x,
    pad_1_y,
    pad_2_x,
    pad_2_y,
    ball_x,
    ball_y,
    scor_1,
    scor_2
  };

  esp_now_send(peer, (uint8_t*)& game_state, sizeof(game_state));

  oled.clearDisplay();
  oled.fillRect(WIDTH/2, 0, 1,HEIGHT, WHITE);

  // PAD #1
  oled.fillRect(pad_1_x, pad_1_y, pad_w, pad_h, WHITE);

  // PAD #2
  oled.fillRect(pad_2_x, pad_2_y, pad_w, pad_h, WHITE);

  oled.fillCircle(ball_x, ball_y, radio, WHITE);

  draw_scores(oled, scor_1, scor_2);  

  oled.display();

}
