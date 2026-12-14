#pragma once

#include <string>

#include "monitor_info.pb.h"

namespace monitor {

// 定义统一的监控接口，让所有具体监控模块遵守相同的接口规范。
// 通过父类指针管理 子类对象 ， 需要虚析构  ，要不然无法调用子类的析构函数
//当一个类准备作为多态基类使用时，通常应该提供虚析构函数。  一般建议 使用默认的 = default
class MonitorInter {
 public:
  MonitorInter() {}
  virtual ~MonitorInter() {}
  virtual void UpdateOnce(monitor::proto::MonitorInfo* monitor_info) = 0;
  virtual void Stop() = 0;  // 不同监控器可能拥有不同的资源。
};
}  // namespace monitor