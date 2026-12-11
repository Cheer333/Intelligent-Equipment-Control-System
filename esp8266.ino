#include <ESP8266WiFi.h>
#define MQTT_MAX_PACKET_SIZE 512
#include <PubSubClient.h>

// ====== 参数配置 ======
const char* ssid       = "your_wifi_ssid";           //wifi名称
const char* password   = "your_wifi_password";       //wifi密码
const char* mqtt_server = "mqtts.heclouds.com";      //onenet域名
const int   mqtt_port   = 1883;                      //端口号
const char* product_id  = "u1mP8LUNQx";              //产品id
const char* device_name = "test1";                   //设备名称
const char* mqtt_pass   = "your_mqtt_password";      //产品密钥

WiFiClient espClient;                 //创建一个WiFi客户端对象
PubSubClient client(espClient);       //创建一个底层wifi tcp对象

String subTopic   = "$sys/" + String(product_id) + "/" + String(device_name) + "/thing/property/set";           //属性设置主题
String replyTopic = "$sys/" + String(product_id) + "/" + String(device_name) + "/thing/property/set_reply";     //属性设置回复主题（不回复平台会显示超时）
String postTopic  = "$sys/" + String(product_id) + "/" + String(device_name) + "/thing/property/post";          //属性上报主题

// ====== 状态与标志位变量 ======
bool   needReply = false;           //回复平台标志位
String replyPayload = "";           //回复报文

bool   needPostRelay = false;       //上报继电器值标志位
int    currentRelayState = 1;       //默认继电器值为1

bool   needPostSpeed = false;       //上报电机转速标志位
int    currentSpeedState = 0;       //默认电机转速为0

String serialBuffer = "";           //串口接收缓冲区
int    post_id = 0;                 //上报报文的id计数器

void setup_wifi() {
  WiFi.begin(ssid, password);       //启动wifi连接
  int try_count = 0;                //40*500 = 20s，20s没连上直接重启芯片
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    if (try_count++ > 40) ESP.restart();
  }
}

void reconnect() {
  while (!client.connected()) {
    if (client.connect(device_name, product_id, mqtt_pass)) {  //如果mqtt断开，连接mqtt平台，连接成功后立刻订阅属性上报主题
      client.subscribe(subTopic.c_str());                      //mqtt函数只认字符数组，需要转化
    } else {
      delay(5000);
    }
  }
}

//mqtt下发回调函数
void callback(char* topic, byte* payload, unsigned int length) {    
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];   //拼成string类型

  // 1. 提取 id，准备回复平台
  int p1 = msg.indexOf("\"id\":\"") + 6;
  int p2 = msg.indexOf("\"", p1);
  if (p1 > 5 && p2 > p1) {
    replyPayload = "{\"id\":\"" + msg.substring(p1, p2) + "\",\"code\":200,\"msg\":\"success\"}";
    needReply = true;
  }

  // 2. 提取开关的值，发送给stm32
  int openIdx = msg.indexOf("\"open\"");
  if (openIdx >= 0) {
    String afterOpen = msg.substring(openIdx + 6);
    int colonIdx = afterOpen.indexOf(':');
    if (colonIdx >= 0) {
      int val = afterOpen.substring(colonIdx + 1).toInt();
      if (val == 0 || val == 1) {
        currentRelayState = val;       
        Serial.print("C:");            
        Serial.println(val);
        needPostRelay = true;         
      }
    }
  }

  // 3. 提取电机转速的值，发送给stm32
  int speedIdx = msg.indexOf("\"speed\"");
  if (speedIdx >= 0) {
    String afterSpeed = msg.substring(speedIdx + 7); // "\"speed\"" 长度为7
    int colonIdx = afterSpeed.indexOf(':');
    if (colonIdx >= 0) {
      int val = afterSpeed.substring(colonIdx + 1).toInt();
     { 
        currentSpeedState = val;
        Serial.print("S:");
        Serial.println(val);
        needPostSpeed = true;
      }
    }
  }
}

// ====== 解析串口并上报 (STM32格式: T:26.5,H:88.2) ======
void parseAndPost(String input) {
  input.trim(); //去掉空格和换行符
  String vT = "", vH = "";
  
  int start = 0;
  while (start < input.length()) {
    int commaIdx = input.indexOf(',', start);     //第一次循环，得到t：26.5 ->key = T，val = 26.5
    String part;                                  //第二次循环，得到h：66.5 ->key = h, val = 66.5
    if (commaIdx == -1) {
      part = input.substring(start);
      start = input.length();
    } else {
      part = input.substring(start, commaIdx);
      start = commaIdx + 1;
    }
    part.trim();
    
    int colonIdx = part.indexOf(':');
    if (colonIdx == -1) continue;
    
    String key = part.substring(0, colonIdx);
    String val = part.substring(colonIdx + 1);
    key.toUpperCase();//转成大写
    
    if (key == "T") vT = val;
    else if (key == "H") vH = val;
  }
  
  if (vT.length() == 0 || vH.length() == 0) return;
  
  // 上报温湿度
  String payload = "{\"id\":\"" + String(post_id++) + 
                   "\",\"version\":\"1.0\",\"params\":{"
                   "\"temperature\":{\"value\":" + vT + "},"
                   "\"wet\":{\"value\":" + vH + "}}}";

  client.publish(postTopic.c_str(), payload.c_str());
}

void setup() {
  Serial.begin(115200);                          //打开串口通信
  setup_wifi();                                  //连接WiFi
  WiFi.setSleepMode(WIFI_NONE_SLEEP);            //关掉休眠！否则容易掉线
  client.setServer(mqtt_server, mqtt_port);      //设置域名和端口号
  client.setKeepAlive(60);                       //每60s发送心跳，告诉平台我还活着
  client.setCallback(callback);                  //一来消息就调用刚刚的回调函数
}

void loop() {
  if (!client.connected()) reconnect();

  // ----- 优先级1：回复平台的 set 命令 (必须最快回复) -----
  if (needReply) {
    client.publish(replyTopic.c_str(), replyPayload.c_str());
    needReply = false;
  }

  // ----- 优先级2：响应继电器控制，立刻单独上报开关状态 -----
  if (needPostRelay) {
    String relayPayload = "{\"id\":\"" + String(post_id++) + 
                          "\",\"version\":\"1.0\",\"params\":{"
                          "\"open\":{\"value\":" + String(currentRelayState) + "}}}";
    client.publish(postTopic.c_str(), relayPayload.c_str());
    needPostRelay = false;
  }

  // ----- 优先级3：响应电机转速控制，立刻单独上报转速状态 -----
  if (needPostSpeed) {
    String speedPayload = "{\"id\":\"" + String(post_id++) + 
                          "\",\"version\":\"1.0\",\"params\":{"
                          "\"speed\":{\"value\":" + String(currentSpeedState) + "}}}";
    client.publish(postTopic.c_str(), speedPayload.c_str());
    needPostSpeed = false;
  }

  // ----- 优先级4：读取串口，处理STM32周期性上报的温湿度 -----
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (serialBuffer.length() > 0) {
        parseAndPost(serialBuffer);
        serialBuffer = "";
        break; // 发完立刻去执行 loop() 保心跳
      }
    } else {
      serialBuffer += c;
    }
  }

  // ----- 底层心跳与接收处理 -----
  client.loop();
}
