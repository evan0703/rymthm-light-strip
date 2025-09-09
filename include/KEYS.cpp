#include<Arduino.h>

#ifndef ESP32_TIMER_KEYS_H  //避免重复定义.
  #define ESP32_TIMER_KEYS_H 
  typedef struct ESP32_TIMER_KEYS_RAM{
    uint8_t KeyIO=0;//按键IO。
    boolean TimerIndex=0;//定时器选择。（false--定时器0；true--定时器1）
    boolean PreLevel=0;//上次引脚电平。
    boolean PreKey=0;//上次按键状态。（true--按下；false--弹起）
    uint8_t KeysNow=0;//当前按键键值。
    uint32_t TIMERONE=500;//单次按键时长上限。t1
    uint32_t TIMERLONG=1500;//长按状态时长下限。t2
    uint32_t TimerNow=0;//本次按键计时。
    uint8_t BufferCount=20;//缓冲大小。
    uint8_t BufferWriteIndex=0;//缓冲保存指针。
    uint8_t BufferReadIndex=0;//缓冲读取指针。
    uint8_t Buffer[20];//按键缓冲。
  };
  static ESP32_TIMER_KEYS_RAM KeysObj;
class ESP32_KEYS{
private:
protected:
  static void Timer_CallBack(void){
    boolean IO_State_Now;
    KeysObj.TimerNow++;//计时（每一次中断1毫秒。）
    IO_State_Now=!digitalRead(KeysObj.KeyIO);//按下为0，弹起为1。取反适应习惯用法。
    if(IO_State_Now!=KeysObj.PreLevel){KeysObj.PreLevel=IO_State_Now;return;}//按键防抖。
    if(IO_State_Now==KeysObj.PreKey){//按键状态没有改变。
      if(IO_State_Now==0){
        if(KeysObj.TimerNow>=KeysObj.TIMERONE){
          if(KeysObj.KeysNow>0){
            KeysObj.Buffer[KeysObj.BufferWriteIndex]=KeysObj.KeysNow;
            KeysObj.BufferWriteIndex=(KeysObj.BufferWriteIndex+1)%KeysObj.BufferCount;
            if(KeysObj.BufferWriteIndex==KeysObj.BufferReadIndex){
              KeysObj.Buffer[KeysObj.BufferWriteIndex]=0;KeysObj.BufferReadIndex=(KeysObj.BufferReadIndex+1)%KeysObj.BufferCount;}//缓冲区溢出。
            }
            KeysObj.KeysNow=0;
            KeysObj.TimerNow=KeysObj.TIMERONE;
          }
          return;
        }//按键弹起状态。
        if(KeysObj.TimerNow<KeysObj.TIMERLONG){return;}//非超长按。
        //这里处理长按。
        KeysObj.TimerNow=KeysObj.TIMERLONG;
        KeysObj.KeysNow=255;
        return;
      }//按键没有变化。
      //下面代码处理按键变化情况。
      KeysObj.PreKey=IO_State_Now;
      if(IO_State_Now==1){
        //按键按下。
        if(KeysObj.KeysNow==0){KeysObj.TimerNow=0;}
      }else{
        //按键弹起。
        if(KeysObj.TimerNow<KeysObj.TIMERONE){
          KeysObj.KeysNow++;
        }else{
          if(KeysObj.TimerNow<KeysObj.TIMERLONG){
            KeysObj.KeysNow++;
            KeysObj.Buffer[KeysObj.BufferWriteIndex]=KeysObj.KeysNow;
            KeysObj.BufferWriteIndex=(KeysObj.BufferWriteIndex+1)%KeysObj.BufferCount;
            if(KeysObj.BufferWriteIndex==KeysObj.BufferReadIndex){KeysObj.Buffer[KeysObj.BufferWriteIndex]=0;KeysObj.BufferReadIndex=(KeysObj.BufferReadIndex+1)%KeysObj.BufferCount;}//缓冲区溢出。
          }
          KeysObj.KeysNow=0;
        }
      }
    }//定时中断程序。
    void SetSystemTimer(boolean TimerIndex){
      //设置硬件定时器中断。
      if(TimerIndex>0){TimerIndex=1;}//false使用硬件定时器0；true使用硬件定时器1。
      hw_timer_t *timerObj=NULL;
      timerObj=timerBegin(TimerIndex,80,true);//使用指定硬件定时器，预分频80，向上计数。
      timerAttachInterrupt(timerObj,Timer_CallBack,true);//设置回调函数，边延触发。
      timerAlarmWrite(timerObj,1000,true);//设定中断计数器值，自动重启计数（循环定时）。
      timerAlarmEnable(timerObj);//开启定时器1。
    }
  public:
    ESP32_KEYS(){KeysObj.KeyIO=0;KeysObj.TimerIndex=0;}
    void begin(void){pinMode(KeysObj.KeyIO, INPUT);SetSystemTimer(KeysObj.TimerIndex);}
    void begin(uint8_t key_io){KeysObj.KeyIO=key_io;begin();}
    void begin(boolean TimerIndex){KeysObj.TimerIndex=TimerIndex;begin();}
    void begin(uint8_t key_io,boolean TimerIndex){KeysObj.KeyIO=key_io;KeysObj.TimerIndex=TimerIndex;begin();}
    void begin(boolean TimerIndex,uint8_t key_io){KeysObj.KeyIO=key_io;KeysObj.TimerIndex=TimerIndex;begin();}
    uint8_t getKey(void){
      uint8_t TemKey;
      if(KeysObj.BufferWriteIndex==KeysObj.BufferReadIndex){
        if(KeysObj.KeysNow==255){
          return 255;
        }else{
            return 0;
        }
      }/*返回0表示所有按键序列已经全部处理；返回255表示当前按键处于”长按“状态。*/
      TemKey=KeysObj.Buffer[KeysObj.BufferReadIndex];
      KeysObj.BufferReadIndex=(KeysObj.BufferReadIndex+1)%KeysObj.BufferCount;
      return TemKey;
    }
};
#endif