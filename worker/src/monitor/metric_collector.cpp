#include "monitor/metric_collector.h"

#include <unistd.h>

#include <memory>

#include "monitor/cpu_load_monitor.h"
#include "monitor/cpu_softirq_monitor.h"
#include "monitor/cpu_stat_monitor.h"
#include "monitor/disk_monitor.h"
#include "monitor/mem_monitor.h"
#include "monitor/host_info_monitor.h"

#ifdef ENABLE_EBPF
#include "monitor/net_ebpf_monitor.h"
#else
#include "monitor/net_monitor.h"
#endif

namespace monitor {

MetricCollector::MetricCollector() {
  // 获取主机名 ，因为 Manager 需要知道这份性能数据究竟来自哪台服务器。
  char hostname[256] = {0};
  if (gethostname(hostname, sizeof(hostname)) == 0) {   // 系统函数 
    hostname_ = hostname;
  } else {
    hostname_ = "unknown";
  }

  // 初始化所有监控器
      //1. 创建一个 CpuLoadMonitor 对象。
      //2. 使用 unique_ptr 管理它。
      //3. 将智能指针放入 monitors_。
      //4. 完成对象所有权转移。
  monitors_.push_back(std::make_unique<CpuLoadMonitor>());
  monitors_.push_back(std::make_unique<CpuStatMonitor>());
  monitors_.push_back(std::make_unique<CpuSoftIrqMonitor>());
  monitors_.push_back(std::make_unique<MemMonitor>());
#ifdef ENABLE_EBPF   // 开启 eBPF：使用 NetEbpfMonitor。// cmake定义的  
  monitors_.push_back(std::make_unique<NetEbpfMonitor>());
#else
  monitors_.push_back(std::make_unique<NetMonitor>());
#endif
  monitors_.push_back(std::make_unique<DiskMonitor>());
  monitors_.push_back(std::make_unique<HostInfoMonitor>());
}

//RAII（Resource Acquisition Is Initialization）。
//对象创建时获取或管理资源，对象销毁时释放资源。
MetricCollector::~MetricCollector() {
  for (auto& monitor : monitors_) {
    monitor->Stop();
  }
}

void MetricCollector::CollectAll(monitor::proto::MonitorInfo* monitor_info) {
  if (!monitor_info) {
    return;
  }

  // 设置主机名
  monitor_info->set_name(hostname_);

  // 调用每个监控器的 UpdateOnce 方法
  //这些监控器目前是按照 vector 中的顺序，由同一个调用线程依次执行的，并没有在 MetricCollector 中为每个监控器单独创建线程。
  for (auto& monitor : monitors_) {
    monitor->UpdateOnce(monitor_info);
  }
}

}  // namespace monitor

/**为什么监控器对象不能每次都重新创建？
 * 1. 性能考虑：创建和销毁对象需要消耗时间和资源。
 * 2. 状态保持：监控器可能需要维护一些状态信息，重新创建会丢失这些信息。
 *    比如 ： 网络监控器 ， 要保留 上一次采集的数据 ， 和这一次采集的数据  ， 计算 接收速率
 * 3. 资源管理：使用智能指针可以更好地管理资源，避免内存泄漏。
 * 4. 监控器不仅负责采集，还承担了部分采样状态的维护，例如保存前一次 CPU、网络、磁盘或软中断计数，用于计算当前时间窗口内的变化率。
 *  */ 
//
