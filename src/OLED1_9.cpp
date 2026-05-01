#include <OLED1_9.h>

// --- heartless ---
// --- 无情 ---

// --- 实例化对象 ---
// SH1106 128x64 I2C 驱动
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, /* reset=*/U8X8_PIN_NONE);
ESP32Encoder encoder;

Preferences prefs;


int mode;
int temp;
int zf;
int speed;
int runTime;
int delayTime;
int count;
int brightness;

MenuItem menuItems[] = {
    {"运行模式", "mode", &mode, 0, 100},
    {"运行温度", "temp", &temp, 0, 100},
    {"运行方向", "zf", &zf, 0, 1, 1},
    {"运行速度", "speed", &speed, 0, 100},
    {"运行时长", "runTime", &runTime, 0, 600, 10},
    {"运行延时", "delayTime", &delayTime, 0, 600, 10},
    {"运行次数", "count", &count, 0, 600},
    // {"TEST1234567", &Test2, 0, 255},
    // {"只能这么长了", &Test4, 0, 255},
    {"屏幕亮度", "brightness", &brightness, 1, 100, 99}};


const int itemCount = sizeof(menuItems) / sizeof(MenuItem);
int currentIndex = 0;    // 当前选中的菜单项
int show_index = 0;      // 当前显示的菜单起始索引
int to_UP_DOWN = 0;      // 当前滚动方向 0: 无, 1: 向下, 2: 向上
bool isEditing = false;  // 是否处于编辑状态
long lastButtonTime = 0; // 上次按键事件的时间戳，用于去抖动

OLED1_9::OLED1_9(int8_t ENCODER_a, int8_t ENCODER_b, int8_t ENCODER_sw)
{
  ENCODER_A = ENCODER_a;
  ENCODER_B = ENCODER_b;
  ENCODER_SW = ENCODER_sw;
}

// 从 Flash 中读取所有参数
void OLED1_9::loadSettings()
{
  prefs.begin("OLEDData", true);              // 以只读模式打开命名空间 "OLEDData"
  for (MenuItem mi : menuItems)
  {
    *mi.value = prefs.getInt(mi.key, mi.value_def);
  }
  // mode = prefs.getInt("mode", 1);
  // temp = prefs.getInt("temp", 1);
  // speed = prefs.getInt("speed", 1);
  // lang = prefs.getInt("lang", 10);
  // daliy = prefs.getInt("daliy", 10);
  // count = prefs.getInt("count", 0);
  // brightness = prefs.getInt("brightness", 80); // 读取 "brightness"，如果不存在则默认 80
  prefs.end();
}

// 将当前参数保存到 OLEDData
void OLED1_9::saveSettings()
{
  prefs.begin("OLEDData", false); // 以读写模式打开命名空间 "OLEDData"
  for (MenuItem mi : menuItems)
  {
    prefs.putInt(mi.key, *mi.value);
  }
  prefs.end();
  // Serial.println("Settings saved to Flash!");
}

// 增加一次运行次数
void OLED1_9::countPlusOne()
{
  prefs.begin("OLEDData", false); // 以读写模式打开命名空间 "OLEDData"
  prefs.putInt("count", count++);
  prefs.end();
}

void OLED1_9::init()
{
  // Serial.begin(115200);

  // 初始化 OLED
  u8g2.begin();
  u8g2.setContrast(255); // 将对比度/亮度调至最高 (0-255)

  loadSettings();        // 从 Flash 中加载参数

  // 初始化编码器
  ESP32Encoder::useInternalWeakPullResistors = puType::up; // 启用内部上拉电阻
  encoder.attachHalfQuad(ENCODER_A, ENCODER_B);            // 20脉冲20定位常用模式
  encoder.setCount(0);

  // 初始化按键
  pinMode(ENCODER_SW, INPUT_PULLUP);
}
void OLED1_9::loop()
{
  static int lastCount = 0;                  // 上一次的编码器计数值
  int currentCount = encoder.getCount() / 2; // 20脉冲定位通常需要除以2

  // 编码器 按键逻辑
  if (digitalRead(ENCODER_SW) == LOW)
  {
    if (millis() - lastButtonTime > 400) // 按钮状态保持时间（可根据执行速率调整）
    {
      if (isEditing)
      {
        // 刚退出编辑模式，立即保存
        saveSettings();
      }
      isEditing = !isEditing;
      lastButtonTime = millis();
    }
  }

  // 1. 编码器 旋转逻辑
  if (currentCount != lastCount)
  {
    int diff = currentCount - lastCount;
    if (!isEditing)
    {
      currentIndex = (currentIndex + diff + itemCount) % itemCount;
    }
    else
    {
      MenuItem &item = menuItems[currentIndex];
      *(item.value) = constrain(*(item.value) + diff, item.minVal, item.maxVal);
    }
    to_UP_DOWN = (diff > 0) ? 1 : 2; // 更新滚动方向
    // Test1 = (diff > 0) ? 1 : 2; // 更新滚动方向
    lastCount = currentCount;
  }

  // --- 极简 UI 绘制逻辑 ---
  u8g2.clearBuffer();
  // u8g2.setFont(u8g2_font_7x14_tf); // 选用稍大且清晰的字体
  // 关键：使用 drawUTF8 显示中文
  u8g2.setFont(u8g2_font_wqy15_t_gb2312b);
  u8g2.setFontDirection(0);

  // 滚动效果
  if (to_UP_DOWN == 2) // 向上滚动
  {
    if (show_index == currentIndex + 1) // 向上滚动到第一行
    {
      show_index = currentIndex;
    }
    else if (currentIndex == itemCount - 1) // 在最顶部 向上滚动
    {
      show_index = itemCount - 4;
    }
    to_UP_DOWN = 0; // 滚动处理完毕，重置滚动方向
  }
  else if (to_UP_DOWN == 1) // 向下滚动
  {
    if (show_index + 4 == currentIndex) // 向下滚动到最后一行
    {
      show_index = currentIndex - 3;
    }
    else if (currentIndex == 0) // 在最底部 向下滚动
    {
      show_index = currentIndex;
    }
    to_UP_DOWN = 0; // 滚动处理完毕，重置滚动方向
  }

  int y_pos = 0; // 每行间隔 16 像素
  // 只绘制当前显示窗口内的4行菜单项
  for (int i = show_index; i < show_index + 4 && i < itemCount; i++)
  {
    y_pos = y_pos + 16; // 每行间隔 16 像素
    if (i == currentIndex)
    {
      // 绘制选中背景 (满宽矩形)
      u8g2.setDrawColor(1);
      u8g2.drawBox(2, y_pos - 16, 128, 16);

      // 选中项文字用反显颜色 (背景白, 文字黑)
      u8g2.setDrawColor(0);
      u8g2.drawUTF8(4, y_pos - 2, menuItems[i].name);

      // 如果处于编辑模式，数值部分用反显颜色并加上上下三角提示
      if (isEditing)
      {
        u8g2.drawTriangle(94, y_pos - 3, 94 - 2, y_pos - 6, 94 + 3, y_pos - 6);  // 下三角
        u8g2.drawTriangle(94, y_pos - 13, 94 - 3, y_pos - 9, 94 + 3, y_pos - 9); // 上三角
      }
      u8g2.drawUTF8(100, y_pos - 2, String(*(menuItems[i].value)).c_str());
      // u8g2.setDrawColor(1); // 恢复画笔颜色
    }
    else
    {
      // 未选中项，正常绘制
      u8g2.setDrawColor(1);
      u8g2.drawUTF8(4, y_pos - 2, menuItems[i].name);
      u8g2.drawUTF8(100, y_pos - 2, String(*(menuItems[i].value)).c_str());
    }
  }
  // --- 3. 绘制右侧微型滚动条 (让 UI 更有高级感) ---
  u8g2.setDrawColor(1);
  int barH = 64 / itemCount;
  u8g2.drawVLine(1, 0, 64);                                               // 细轴
  u8g2.drawBox(0, currentIndex * (64 - barH) / (itemCount - 1), 1, barH); // 滑块

  u8g2.sendBuffer();
}

