#pragma once

#include <string>
#include <unordered_map>

#include "monitor/monitor_inter.h"
#include "monitor_info.pb.h"

namespace monitor {
class CpuStatMonitor : public MonitorInter {
  // struct CpuStat {
  //   std::string cpu_name;
  //   float user;
  //   float system;
  //   float idle;
  //   float nice;
  //   float io_wait;
  //   float irq;
  //   float soft_irq;
  //   float steal;
  //   float guest;
  //   float guest_nice;
  // };
  struct CpuStat {
    std::string cpu_name;
    uint64_t  user;
    uint64_t  system;
    uint64_t  idle;
    uint64_t  nice;
    uint64_t  io_wait;
    uint64_t  irq;
    uint64_t  soft_irq;
    uint64_t  steal;
    uint64_t  guest;
    uint64_t  guest_nice;
  };
public:
  CpuStatMonitor() {}
  void UpdateOnce(monitor::proto::MonitorInfo* monitor_info) override;
  void Stop() override {}

private:

 //这个容器保存每个 CPU 核心上一次的统计数据。按照 CPU 名称保存
  std::unordered_map<std::string, struct CpuStat> cpu_stat_map_;
};

}  // namespace monitor
