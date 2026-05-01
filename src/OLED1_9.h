#ifndef OLED1_9_H  // 如果没定义过
#define OLED1_9_H  // 那么定义它
#include <U8g2lib.h>
#include <Wire.h>
#include <ESP32Encoder.h>
#include <Preferences.h>

// --- 菜单逻辑变量 ---
struct MenuItem
{
  const char *name;
  const char *key;
  int *value;
  int minVal;
  int maxVal;
  int value_def = 0;
};

extern int mode;
extern int temp;
extern int zf;
extern int speed;
extern int runTime;
extern int delayTime;
extern int count;
extern int brightness;

class OLED1_9 {
public: 
    // --- 引脚定义 ---
    int ENCODER_A;
    int ENCODER_B;
    int ENCODER_SW;
    OLED1_9(int8_t ENCODER_a, int8_t ENCODER_b, int8_t ENCODER_sw);
    // 从 Flash 中读取所有参数
    void loadSettings();
    // 将当前参数保存到 Flash
    void saveSettings();
    void init();// 初始化
    void loop();// 初始化
    void countPlusOne();// 增加一次运行次数
};

#endif