#include <Arduino.h>
#include <OLED1_9.h>
#include <TimerOne.h>

OLED1_9 oled19(5, 18, 19); // 初始化 OLED 引脚
HardwareSerial MySerial(2); // 初始化 UART
// 2. 定义 UART2 对应的安全引脚
#define RX_PIN 16
#define TX_PIN 17
// 油泵执行开关按钮
#define OIL_EN_PIN 34
// 油泵执行失能
#define OIL_UN_PIN 15
// 油泵执行方向
#define OIL_ZF_PIN 27
// 定义 PWM 参数设置引脚 (模式3) [ freq 频率 (Hz)：每秒发出 5000 个脉冲， resolution 分辨率 (位)：8位代表占空比范围是 0 到 255 (2的8次方) ]
#define PWM_PIN 26
#define PWM_FREQ_PIN 1000
#define PWM_RESOLUTION_PIN 8
// 定义 DAC 引脚 (模式1)
#define DAC_PIN 25
// 定义 数字电位器（0-5V） 引脚 (模式2)
#define X9C104S_CS_PIN 14
#define X9C104S_INC_PIN 13
#define X9C104S_UD_PIN 12

// --- 计时器专用的 3 个核心变量 ---
// ⚠️ 必须用 unsigned long，因为 millis() 运行 50 天后会非常大
unsigned long dMillis = millis(); // 下次运行时间
unsigned long stopMillis = millis(); // 本次停止时间

int remainingTime = 0;  // 记录倒计时的剩余时间（秒）
bool isRunning = false; // 记录当前设备是否处于“正在运行”状态
bool toRun = false; // 记录当前程序是否处于“可运行”状态


// 核心函数：移动数字电位器
// 这里的 up 参数表示增加还是减少，steps 参数表示要移动多少步
void movePot(bool up, int steps) {
  digitalWrite(X9C104S_UD_PIN, up ? HIGH : LOW); // 设置方向：HIGH为增加，LOW为减小
  digitalWrite(X9C104S_CS_PIN, LOW);             // 选中芯片
  
  for (int i = 0; i < steps; i++) {
    digitalWrite(X9C104S_INC_PIN, LOW);          // 制造一个下降沿脉冲
    delayMicroseconds(20);            // 等待电平稳定
    digitalWrite(X9C104S_INC_PIN, HIGH);
    delayMicroseconds(20);
  }
  
  digitalWrite(X9C104S_CS_PIN, HIGH);            // 抬高CS，保存当前位置
}

// 油泵失能
void oilUN(bool run = toRun){
    if (run)
    {
        toRun = false; // 失能时状态改为“未运行”
        isRunning = false; // 失能时状态改为“未运行”
        dacWrite(DAC_PIN, 0); // 输出 0电压 (模式1)
        movePot(false, 100); // 电位器“归零” (模式2)
        ledcWrite(PWM_PIN, 0); // 输出 PWM 占空比 (模式3)

        // digitalWrite(OIL_UN_PIN, LOW); // 初始化为 HIGH
        Serial.println("oilUN(0)"); // DEBUG
    }
    
}

// 持续转动油泵 - 方向 - 定速 - 油泵使能 TODO
void runBump(int iSpeed, bool zf = true, bool en = true){
    
    digitalWrite(OIL_ZF_PIN, zf?HIGH:LOW); // 输出转动方向的 电平信号
    
    // 输出 转动速度的对应电压 (模式1) DAC引脚的电压范围是 0-3.3V
    dacWrite(DAC_PIN, map(iSpeed, 0, 100, 0, 255));

    // 输出 转动速度的对应电压 (模式2) 数字电位器（0-5V） 
    movePot(true, map(iSpeed, 0, 100, 0, 31)); // 电位器的步数范围是 0-31

    // 输出 转动速度的对应频率和空占比 (模式3) PWM（0-3.3V） + TXS0108E 电平转换 (0-5V)
    ledcWrite(PWM_PIN, map(iSpeed, 0, 100, 0, 255)); // 输出 PWM：直接向引脚写入占空比数值

    Serial.print("runBump("); // DEBUG
    Serial.print(iSpeed); // DEBUG
    Serial.println(")"); // DEBUG
}

// 进入运行模式的逻辑
void run(){
    toRun = true;
    Serial.print("toRun()"); // DEBUG

// MenuItem menuItems[] = {
//     {"运行模式", "mode", &mode, 0, 100},
//     {"运行温度", "temp", &temp, 0, 100},
//     {"运行速度", "speed", &speed, 0, 100},
//     {"运行时长", "runTime", &runTime, 0, 600, 10},
//     {"运行延时", "daliy", &daliy, 0, 600, 10},
//     {"运行次数", "count", &count, 0, 600},
//     // {"TEST1234567", &Test2, 0, 255},
//     // {"只能这么长了", &Test4, 0, 255},
//     {"屏幕亮度", "brightness", &brightness, 1, 100, 99}};
    if (mode == 1){ // 模式1：定时运行
        if (!isRunning && dMillis < millis()) // 如果不在运行中 且 已到达了运行时间
        {
            isRunning = true;
            // 运行油泵
            runBump(speed, zf);
            stopMillis = runTime * 1000 + millis();
            oled19.countPlusOne(); // 增加一次运行次数
        } else if (isRunning && stopMillis < millis()) { // 在运行中 且 已到达了停止时间
            // 油泵失能
            oilUN();
            dMillis = delayTime * 1000 + millis(); //  1000 毫秒（1秒）
            isRunning = false;
        }
    } else if (mode == 2){ // 模式2：开关按钮运行
        if (!isRunning) // 如果不在运行中
        {
            isRunning = true;
            // 运行油泵
            runBump(speed, zf);
        }
    }

}

// static float UART2_COM_DATA = 0;
unsigned long _startMillis = millis();
unsigned long _timeout = 20; // MySerial.getTimeout();
// static String its;
static String ret;
int c;
// 检查是否有来自 ESP32 UART2 的数据
float UART2_COM_DATA()
{
    if (MySerial.available() > 0)
    {
        // int i = 128;
        // while (i--) {
        //     c = MySerial.read();
        //     if (c < 0) {continue;}
        //     ret += (char)c;
        // }
        _startMillis = millis();
        // Serial.println(_timeout);
        // Serial.println(_startMillis);
        while (millis() - _startMillis < _timeout)
        {
            c = MySerial.read();
            if (c < 0)
            {
                continue;
            }
            ret += (char)c;
        }
        // Serial.println(millis());

        // its = ret ? ret : "0";
        // 读取一行数据，直到遇到换行符
        // its = MySerial.readString(); // Until('\n');
        // Serial.println(its);
        // Serial.println(its.toFloat());
        // UART2_COM_DATA = its.toFloat();
        // 打印到电脑屏幕上
        // Serial.print(temp);
        // Serial.print("收到数据: ");
        // Serial.println(incomingTemp);
        return ret.toFloat();
    }
    return millis() - _startMillis < 10000 ? ret.toFloat() : 0; // 如果在超时时间内没有新数据，返回之前的数据，否则返回0
}

void setup()
{
    pinMode(OIL_EN_PIN, INPUT); // 油泵开关
    // pinMode(OIL_UN_PIN, OUTPUT); // 油泵执行失能
    pinMode(OIL_ZF_PIN, OUTPUT); // 油泵执行方向
    // pinMode(21, INPUT_PULLDOWN); // 开关 // 使用内部上拉电阻，开关另一端接地

    pinMode(X9C104S_CS_PIN, OUTPUT);
    pinMode(X9C104S_INC_PIN, OUTPUT);
    pinMode(X9C104S_UD_PIN, OUTPUT);

    digitalWrite(X9C104S_CS_PIN, HIGH);  // 默认不选中
    digitalWrite(X9C104S_INC_PIN, HIGH); // 脉冲初始为高电平
    

    // 1. 初始化 PWM：绑定引脚，设置频率和分辨率
    ledcAttach(PWM_PIN, PWM_FREQ_PIN, PWM_RESOLUTION_PIN);


    Serial.begin(115200); // 初始化串口通信，波特率为 115200
    // 初始化 OLED
    oled19.init();

    // 这是跟外部硬件模块通信的初始化
    // 参数依次为：波特率, 协议格式, RX引脚, TX引脚
    // 【关键】：这里的 9600 必须和你要接的那个硬件模块的说明书严格一致！
    MySerial.begin(9600, SERIAL_8N1, RX_PIN, TX_PIN); // , false, 20);
    // MySerial.setTimeout(20); // 将超时改为 10ms，减少卡顿感

    
    oilUN(true); // 启动先执行关闭油泵
}

void loop()
{
    Serial.print("loop()"); // DEBUG
    oled19.loop(); // OLED 显示屏刷新

    // 油泵开关开启 并且 运行模式不为0，执行油泵控制
    if (digitalRead(OIL_EN_PIN) == HIGH && mode > 0)
    {
        // 当温度大于设定温度后
        if (UART2_COM_DATA() >= temp)
        {
            run(); // 进入运行模式
        } else {
            oilUN(); // 油泵失能
        }
    }
    else
    {
        oilUN(); // 油泵失能
        if (mode == 2)
        {
            isRunning = false; // 模式2：开关按钮运行，油泵失能时也要把状态改为“未运行”
        }
    }
}
