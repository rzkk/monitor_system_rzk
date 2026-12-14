#pragma once

#include <memory>
#include <string>
#include <vector>

#include "monitor/monitor_inter.h"
#include "monitor_info.pb.h"

namespace monitor {

class MetricCollector {
 public:
  MetricCollector();
  ~MetricCollector();

  // 采集所有指标并填充到 MonitorInfo
  void CollectAll(monitor::proto::MonitorInfo* monitor_info);

 private:
 // 保存的是父类 的unique_ptr 
  // 本项目的监控器需要按顺序统一执行 , 不需要通过某个 key 查找监控器。
  std::vector<std::unique_ptr<MonitorInter>> monitors_;  // 保存了多个监控器对象
  std::string hostname_;  //它保存当前 Worker 所在服务器的主机名
};

}  // namespace monitor
