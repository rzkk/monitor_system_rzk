#include <iostream>
#include <string>
#include <thread>
#include <chrono>  //时间相关操作

#include "rpc/monitor_pusher.h"   //项目自定义的监控数据推送器 ，项目自己实现的头文件

// constexpr :  编译常量
constexpr char kDefaultManagerAddress[] = "localhost:50051";
constexpr int kDefaultPushInterval = 10;  // 秒
//目前只是一个定义好的辅助函数，暂时没有实际执行。
void PrintUsage(const char* program) {
  std::cout << "Usage: " << program << " <manager_address> [interval_seconds]"
            << std::endl;
  std::cout << "  manager_address: 管理者服务器地址 (如 192.168.1.100:50051)"
            << std::endl;
  std::cout << "  interval_seconds: 推送间隔秒数 (默认 10)" << std::endl;
}

int main(int argc, char* argv[]) {
  std::string manager_address = kDefaultManagerAddress;
  int interval_seconds = kDefaultPushInterval;     //推送间隔秒数 (默认 10)

  // 解析命令行参数
  /*notes
    命令行参数解析
      参数	    内容	                  含义
      argc	    3	                 一共有 3 个参数
      argv[0]	./worker	            程序名称
      argv[1]	192.168.1.100:50051	  Manager 地址
      argv[2]	  5	                    推送间隔 
  */
  if (argc > 1) {
    manager_address = argv[1]; // 管理者服务器地址
  }
  if (argc > 2) {
    interval_seconds = std::stoi(argv[2]); // 字符串转换为整数
    if (interval_seconds <= 0) {
      interval_seconds = kDefaultPushInterval;
    }
  }

  std::cout << "Starting Monitor Server (Push Mode)..." << std::endl;
  std::cout << "Manager address: " << manager_address << std::endl;
  std::cout << "Push interval: " << interval_seconds << " seconds" << std::endl;

  // 创建并启动推送器
  monitor::MonitorPusher pusher(manager_address, interval_seconds);
  pusher.Start();

  // 主线程保持运行
  // 改进  ： 增加信号处理，让主线程收到退出信号后，调用 pusher.Stop()，再正常返回。
  std::cout << "Press Ctrl+C to exit." << std::endl;
  while (true) {
    std::this_thread::sleep_for(std::chrono::seconds(60));
  }

  return 0;
}
/**notes : 
 * 为什么 main.cpp 不直接采集 CPU 和内存，而是创建一个 MonitorPusher？

因为项目采用了模块化设计。
main.cpp 负责启动程序。
MonitorPusher 负责周期性采集和推送。
MetricCollector 负责统一管理采集器。
各个 Monitor 负责具体的指标采集。
 * 
 */

