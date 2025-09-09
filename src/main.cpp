#include <Arduino.h>
#include <driver/i2s.h>
#include "arduinoFFT.h"
#include "FastLED.h"
// #include <AceButton.h>
// using namespace ace_button;

#include <Ticker.h>
#include "OneButton.h"


// you shouldn't need to change these settings
#define SAMPLE_BUFFER_SIZE 512
#define SAMPLE_RATE 20480
// most microphones will probably default to left channel but you may need to tie the L/R pin low
#define I2S_MIC_CHANNEL I2S_CHANNEL_FMT_ONLY_LEFT
// either wire your microphone to the same pins or change these to match your wiring
#define I2S_MIC_SERIAL_CLOCK GPIO_NUM_14
#define I2S_MIC_LEFT_RIGHT_CLOCK GPIO_NUM_15
#define I2S_MIC_SERIAL_DATA GPIO_NUM_32

long raw_samples[SAMPLE_BUFFER_SIZE];

double FFT_MajorPeak = 0;
double FFT_Magnitude = 0;
double vReal[SAMPLE_BUFFER_SIZE];
double vImag[SAMPLE_BUFFER_SIZE];
arduinoFFT FFT = arduinoFFT( vReal, vImag, SAMPLE_BUFFER_SIZE, SAMPLE_RATE/2 );

unsigned long millisesonds;

int fre_perBIN = SAMPLE_RATE/2/SAMPLE_BUFFER_SIZE;
int from_fre = 200;
int to_fre = 220;
int from_bin = from_fre/fre_perBIN;
int to_bin = to_fre/fre_perBIN+1;
int divided_num = to_bin - from_bin; 
int magnitudes;
int squelch = 8;
int gain = 30;
int pre_magnitudes = 0;
int lighting_num;
int top_led;




#define LED_PIN     27

#define BUTTON_PIN    33


OneButton button1(BUTTON_PIN, true,true);



#define NUM_LEDS     55
#define LED_TYPE    WS2812B
#define COLOR_ORDER GRB

int light_mode = 0;

uint8_t gHue = 0; // rotating "base color" used by many of the patterns
uint8_t brightness = 250;

CRGBPalette16 currentPalette_1  = RainbowColors_p;
TBlendType    currentBlending_1 = LINEARBLEND;
CRGBPalette16 currentPalette_2  = RainbowColors_p;
TBlendType    currentBlending_2 = LINEARBLEND;
CRGBPalette16 currentPalette_3  = RainbowColors_p;
TBlendType    currentBlending_3 = LINEARBLEND;
CRGBPalette16 currentPalette_4  = RainbowColors_p;
TBlendType    currentBlending_4 = LINEARBLEND;

CRGB leds[NUM_LEDS];

// don't mess around with this
i2s_config_t i2s_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate = SAMPLE_RATE,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 4,
    .dma_buf_len = 1024,
    .use_apll = false,
    .tx_desc_auto_clear = false,
    .fixed_mclk = 0};

// and don't mess around with this
i2s_pin_config_t i2s_mic_pins = {
    .bck_io_num = I2S_MIC_SERIAL_CLOCK,
    .ws_io_num = I2S_MIC_LEFT_RIGHT_CLOCK,
    .data_out_num = I2S_PIN_NO_CHANGE,
    .data_in_num = I2S_MIC_SERIAL_DATA};


int fft_get(){
  delay(1);
  // read from the I2S device
  size_t bytes_read = 0;
  i2s_read(I2S_NUM_0, raw_samples, sizeof(int32_t) * SAMPLE_BUFFER_SIZE, &bytes_read, portMAX_DELAY);
  //Serial.printf("bytes read %d\n", bytes_read);
  //Serial.printf("size of %d\n", sizeof(int32_t));
  int samples_read = bytes_read / sizeof(int32_t);
  //Serial.printf("samples read %d\n", samples_read);
  
  
  // // dump the samples out to the serial channel.
  for (int i = 0; i < samples_read; i++)
  {
    // Serial.printf("samples %d: %ld\n", i,raw_samples[i]);  
    vReal[i] = fabs(double(raw_samples[i] >> 16));
    vImag[i] = double(0);   
  }

  // for (int i = 0; i < samples_read; i++){
  //   Serial.printf("vreal (%d): %lf\n", i,vReal[i]);
  // }


  FFT.Windowing( FFT_WIN_TYP_HAMMING, FFT_FORWARD );      // Weigh data
  FFT.Compute( FFT_FORWARD );                             // Compute FFT
  FFT.ComplexToMagnitude();                               // Compute magnitudes
  FFT.MajorPeak(&FFT_MajorPeak, &FFT_Magnitude); 


  for (int i = from_bin; i <= to_bin; i++)
  {
    magnitudes += int(vReal[i])/16;
  }

  magnitudes = magnitudes/divided_num;

  magnitudes = constrain((int)magnitudes,0,255);

  return magnitudes;
}


#define max_ampl 50
#define max_over_count 3
int over_count = 0;
int last_value = 0;

int ampl_chatt_filter() {
  int curr_value;
  int new_value;
  curr_value = fft_get();
  if(abs((curr_value - last_value)) > max_ampl){
    new_value = last_value;
    over_count ++;
    if ( over_count > max_over_count)
    {
      new_value = curr_value;
      over_count = 0;
    }
  }
  else{
    new_value = curr_value;
    over_count = 0;
  }

  last_value = new_value;

  return new_value;       
}


  #define FILTER_N 10
int median_aver_filter() {

  int i, j;
  int filter_temp, filter_sum = 0;
  int filter_buf[FILTER_N];
  for(i = 0; i < FILTER_N; i++) {
    filter_buf[i] = ampl_chatt_filter();
    // filter_buf[i] = fft_get();
  }
  // 采样值从小到大排列（冒泡法）
  for(j = 0; j < FILTER_N - 1; j++) {
    for(i = 0; i < FILTER_N - 1 - j; i++) {
      if(filter_buf[i] > filter_buf[i + 1]) {
        filter_temp = filter_buf[i];
        filter_buf[i] = filter_buf[i + 1];
        filter_buf[i + 1] = filter_temp;
      }
    }
  }
  // 去除最大最小极值后求平均
  for(i = 1; i < FILTER_N - 1; i++) filter_sum += filter_buf[i];
  return filter_sum / (FILTER_N - 2);
}

int Filter_Value;
int Value;
#define lag_num 0.4
int lag_filter() {
  int NewValue;
  NewValue = median_aver_filter();
  Value = (int)((float)NewValue * lag_num + (1.0 - lag_num) * (float)Value);
  return Value;
}




#define NOISE 20
void noise_remove(){
  int n;
  n = lag_filter();
  //n = ampl_chatt_filter();
  Serial.printf("fliter =  %d\n", n); 
  n= (n <= NOISE) ? 0 : abs(n - NOISE);
  lighting_num = map(n,0,235,0,NUM_LEDS);
  
  // lighting_num = (n <= NOISE) ? 0 : abs(n - NOISE);
  Serial.printf("noise removed =  %d\n", lighting_num); 
  
}

uint8_t shut_light_num = NUM_LEDS;
void shut_light(){
        FastLED.clear();
        
        while (shut_light_num > 0)
        {
          
          fill_solid(leds,shut_light_num,CRGB::White);
          FastLED.show();
          EVERY_N_MILLISECONDS(50){shut_light_num--;}
          FastLED.clear();
        }
        FastLED.clear();
        FastLED.show();
        // Serial.printf("count =  %d\n", case3_count);
  
}

void music_light(){
          FastLED.clear();
          noise_remove();
          fill_rainbow( leds, lighting_num, gHue, 7);
          // if(top_led < 0) top_led = 0;
          //   else if(lighting_num > top_led) top_led = lighting_num;
          // leds[top_led] = CRGB::White;
          // EVERY_N_MILLISECONDS(80) {if (top_led > 0) top_led -= 1;}
          EVERY_N_MILLISECONDS( 20 ) { gHue++; } 
          FastLED.show();

}

void music_half_light(){
  FastLED.clear();
  
        noise_remove();
        {uint8_t color_index = 0;
         
          for(uint8_t i = 0; i < int(lighting_num/2+0.5); i++) {
            leds[int(NUM_LEDS/2)+i] = ColorFromPalette( RainbowColors_p, color_index, brightness, currentBlending_1);
            leds[int(NUM_LEDS/2)-i] = ColorFromPalette( RainbowColors_p, color_index, brightness, currentBlending_1);
            color_index += 3;
          }}
          FastLED.show();
}

uint8_t lighton_num = 0;
void  flow_light_on(){
  
        FastLED.clear();
      

        while (lighton_num < NUM_LEDS)
        {
          // Serial.printf("light mode =  %d,count = %d\n", light_mode,case2_count);
          fill_solid(leds,lighton_num,CRGB::White);
          FastLED.show();
          EVERY_N_MILLISECONDS(50){lighton_num++;}
      
        }
        fill_solid(leds,NUM_LEDS,CRGB::White);
        FastLED.show();
}

void  running_light(){
          fill_solid( currentPalette_3, 16, CRGB::White);



        for (int i = 0; i < 13; i++)
        {

          for (int j = 0; j < NUM_LEDS-12; j++)
          { int bright = 0;
            int mod = j%12;
            
           switch (mod)
           {
            case 0:
            bright = 50;
            break;
            case 1:
            bright = 50;
            break;
            case 2:
            bright = 50;
            break;
            case 3:
            bright = 50;
            break;
            case 4:
            bright = 50;
            break;
            case 5:
            bright = 50;
            break;
           
           default:
           bright = 0;
            break;
           }
  
            leds[i+j] = ColorFromPalette( currentPalette_3, 0, bright, LINEARBLEND);
  
          }

          FastLED.show();
          FastLED.clear();
          delay(50);

        }
}

void meteor(){
   FastLED.clear();
   
        fill_solid( currentPalette_4, 16, CRGB::White);

        for (int i = 0; i < 10; i++)
        {

          for (int j = 0; j < NUM_LEDS-10; j++)
          { int bright = 0;
            int mod = j%10;
            
           switch (mod)
           {
            case 0:
            bright = 5;
            break;
            case 1:
            bright = 15;
            break;
            case 2:
            bright = 30;
            break;
            case 3:
            bright = 70;
            break;
            case 4:
            bright = 100;
            break;
            // case 5:
            // bright = 250;
            // break;
           
           default:
           bright = 0;
            break;
           }

            // Serial.printf("j =  %d   mod = %d bright = %d\n", j,mod,bright);
          
            
            leds[i+j] = ColorFromPalette( currentPalette_4, 0, bright, LINEARBLEND);
            
            
          }

          FastLED.show();
          FastLED.clear();
          delay(50);

        }
}

void led_pattern(){
  // Serial.printf("light mode =  %d\n", light_mode);
  switch(light_mode){
      
        case 0:
        
          music_light();
          lighton_num = 0;
          shut_light_num = NUM_LEDS;

        break;

        case 1:
          music_half_light();
          lighton_num = 0;
          shut_light_num = NUM_LEDS;

        break;
   
        case 2:
        flow_light_on();
        shut_light_num = NUM_LEDS;
        
        break;

        case 3:

       running_light();
       lighton_num = 0;
          shut_light_num = NUM_LEDS;
        break;

        case 4:
       meteor();
       lighton_num = 0;
        shut_light_num = NUM_LEDS;
 
        break;

        case 5:
       shut_light();
       lighton_num = 0;
 
        break;
  }
}



ICACHE_RAM_ATTR void checkTicks()
{
  // include all buttons here to be checked
  button1.tick(); // just call tick() to check the state.
}

void click1() {
  light_mode++;
  if (light_mode >4)
  {
    light_mode = 0;
  }
  
} // click1


// This function will be called when the button1 was pressed 2 times in a short timeframe.
void doubleclick1() {
  // Serial.println("Button 1 doubleclick.");
} // doubleclick1

// This function will be called once, when the button1 is pressed for a long time.
void longPressStart1() {
  // Serial.println("Button 1 longPress start");
} // longPressStart1


// This function will be called often, while the button1 is pressed for a long time.
void longPress1() {
  // Serial.println("Button 1 longPress...");
  light_mode = 5;
} // longPress1


// This function will be called once, when the button1 is released after beeing pressed for a long time.
void longPressStop1() {
  // Serial.println("Button 1 longPress stop");
} // longPressStop1



void setup()
{
  // we need serial output for the plotter
  Serial.begin(115200);
  // start up the I2S peripheral
  i2s_driver_install(I2S_NUM_0, &i2s_config, 0, NULL);
  i2s_set_pin(I2S_NUM_0, &i2s_mic_pins);

  FastLED.addLeds<LED_TYPE, LED_PIN, COLOR_ORDER>(leds, NUM_LEDS);
  FastLED.setBrightness(brightness);  //0~255

  
  button1.attachClick(click1);
  button1.attachDoubleClick(doubleclick1);
  button1.attachLongPressStart(longPressStart1);
  button1.attachLongPressStop(longPressStop1);
  button1.attachDuringLongPress(longPress1);
  attachInterrupt(digitalPinToInterrupt(BUTTON_PIN), checkTicks, CHANGE);

  // keyobj.begin(BUTTON_PIN,true);//使用GPIO0,定时器1，初始化按键状态机。

  // Touch_init();

}


void loop()
{
  // millisesonds = millis();
  // FastLED.clear();

  

  led_pattern();

  button1.tick();
  
  

}



