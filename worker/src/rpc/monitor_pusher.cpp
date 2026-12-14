#include "rpc/monitor_pusher.h"

#include <iostream>
#include <chrono>

namespace monitor {

//  - Channel：通信通道。
//  - Stub：客户端 RPC 调用代理。
//  - Server：服务端。
//  - RPC：远程过程调用。
MonitorPusher::MonitorPusher(const std::string& manager_address,
                             int interval_seconds)
    : manager_address_(manager_address),
      interval_seconds_(interval_seconds),
      running_(false) {
  // 创建 gRPC channel 和 stub
  //Channel 可以理解为客户端与远程服务之间的通信通道
  auto channel = grpc::CreateChannel(manager_address,grpc::InsecureChannelCredentials());
  //Stub 是由 Protobuf/gRPC 根据 .proto 文件生成的客户端代理对象。Worker 以后就可以通过 Stub 调用 Manager 提供的 RPC 接口。
  stub_ = monitor::proto::GrpcManager::NewStub(channel);

  // 创建指标采集器
  collector_ = std::make_unique<MetricCollector>();  //表示 MonitorPusher 独占一个 MetricCollector 对象。
}

MonitorPusher::~MonitorPusher() {
  Stop();
}

void MonitorPusher::Start() {
  if (running_) {  //running_ :std::atomic_bool 类型 ，  表示系统现在是否已经在运行
    return;
  }
  running_ = true;
  //新线程执行当前对象的 PushLoop() 成员函数。
  thread_ = std::make_unique<std::thread>(&MonitorPusher::PushLoop, this);
  std::cout << "MonitorPusher started, pushing to " << manager_address_
            << " every " << interval_seconds_ << " seconds" << std::endl;
}
// 
void MonitorPusher::Stop() {
  running_ = false;
  if (thread_ && thread_->joinable()) {
    thread_->join();
  }
}
//循环执行的后台任务
void MonitorPusher::PushLoop() {
// 1  判断是否继续运行
  while (running_) {
// 2 执行一次采集和推送
    if (!PushOnce()) {    //PushOnce() 是实际完成工作的函数。
      std::cerr << "Failed to push monitor data to " << manager_address_ << std::endl;
    }
// 3 等待下一次推送 : 每次休眠后都会检查 running_  
    // 问题： 每次推送耗时并没有从等待时间中扣除。所以实际采集周期大致是： T = T_{collect} + T_{rpc} + T_{interval}
    // 等待指定间隔
    for (int i = 0; i < interval_seconds_ && running_; ++i) {
      std::this_thread::sleep_for(std::chrono::seconds(1));
    }
  }
}

// 一次完整推送的过程
bool MonitorPusher::PushOnce() {
//step 1 :  采集监控数据
  //创建一个 Protobuf 数据对象, 然后调用 MetricCollector, 调用 CPU、内存、磁盘、网络等不同监控器，将数据填充到 info 中。
  monitor::proto::MonitorInfo info;
  collector_->CollectAll(&info);

  // 打印采集到的所有指标
  std::cout << "\n================== Collected Metrics ==================" << std::endl;
  
  // 主机信息
  if (info.has_host_info()) {
    std::cout << "[Host] Hostname: " << info.host_info().hostname()
              << ", IP: " << info.host_info().ip_address() << std::endl;
  }
  
  // CPU 统计信息 - 所有核心
  std::cout << "\n--- CPU Statistics ---" << std::endl;
  for (int i = 0; i < info.cpu_stat_size(); ++i) {
    const auto& cpu = info.cpu_stat(i);
    std::cout << "[" << cpu.cpu_name() << "] "
              << "Total: " << cpu.cpu_percent() << "%, "
              << "User: " << cpu.usr_percent() << "%, "
              << "System: " << cpu.system_percent() << "%, "
              << "Nice: " << cpu.nice_percent() << "%, "
              << "Idle: " << cpu.idle_percent() << "%, "
              << "IOWait: " << cpu.io_wait_percent() << "%, "
              << "IRQ: " << cpu.irq_percent() << "%, "
              << "SoftIRQ: " << cpu.soft_irq_percent() << "%" << std::endl;
  }
  
  // CPU 负载
  if (info.has_cpu_load()) {
    std::cout << "\n--- CPU Load ---" << std::endl;
    std::cout << "[Load] 1min: " << info.cpu_load().load_avg_1()
              << ", 5min: " << info.cpu_load().load_avg_3()
              << ", 15min: " << info.cpu_load().load_avg_15() << std::endl;
  }
  
  // 内存信息 - 所有字段
  if (info.has_mem_info()) {
    const auto& mem = info.mem_info();
    std::cout << "\n--- Memory Info ---" << std::endl;
    std::cout << "[Memory] Used: " << mem.used_percent() << "%" << std::endl;
    std::cout << "  Total: " << mem.total() << " MB, "
              << "Free: " << mem.free() << " MB, "
              << "Avail: " << mem.avail() << " MB" << std::endl;
    std::cout << "  Buffers: " << mem.buffers() << " MB, "
              << "Cached: " << mem.cached() << " MB, "
              << "SwapCached: " << mem.swap_cached() << " MB" << std::endl;
    std::cout << "  Active: " << mem.active() << " MB, "
              << "Inactive: " << mem.inactive() << " MB" << std::endl;
    std::cout << "  ActiveAnon: " << mem.active_anon() << " MB, "
              << "InactiveAnon: " << mem.inactive_anon() << " MB" << std::endl;
    std::cout << "  ActiveFile: " << mem.active_file() << " MB, "
              << "InactiveFile: " << mem.inactive_file() << " MB" << std::endl;
    std::cout << "  Dirty: " << mem.dirty() << " MB, "
              << "Writeback: " << mem.writeback() << " MB" << std::endl;
    std::cout << "  AnonPages: " << mem.anon_pages() << " MB, "
              << "Mapped: " << mem.mapped() << " MB" << std::endl;
    std::cout << "  KReclaimable: " << mem.kreclaimable() << " MB, "
              << "SReclaimable: " << mem.sreclaimable() << " MB, "
              << "SUnreclaim: " << mem.sunreclaim() << " MB" << std::endl;
  }
  
  // 网络信息 - 所有网卡所有字段
  if (info.net_info_size() > 0) {
    std::cout << "\n--- Network Info ---" << std::endl;
    for (int i = 0; i < info.net_info_size(); ++i) {
      const auto& net = info.net_info(i);
      std::cout << "[" << net.name() << "]" << std::endl;
      std::cout << "  Recv: " << net.rcv_rate() << " B/s ("
                << net.rcv_packets_rate() << " pkt/s)" << std::endl;
      std::cout << "  Send: " << net.send_rate() << " B/s ("
                << net.send_packets_rate() << " pkt/s)" << std::endl;
      std::cout << "  Errors(in/out): " << net.err_in() << "/" << net.err_out()
                << ", Drops(in/out): " << net.drop_in() << "/" << net.drop_out() << std::endl;
    }
  }
  
  // 磁盘信息 - 所有磁盘所有字段
  if (info.disk_info_size() > 0) {
    std::cout << "\n--- Disk Info ---" << std::endl;
    for (int i = 0; i < info.disk_info_size(); ++i) {
      const auto& disk = info.disk_info(i);
      std::cout << "[" << disk.name() << "]" << std::endl;
      std::cout << "  Read: " << disk.read_bytes_per_sec() / 1024.0 << " KB/s, "
                << "IOPS: " << disk.read_iops() << ", "
                << "Latency: " << disk.avg_read_latency_ms() << " ms" << std::endl;
      std::cout << "  Write: " << disk.write_bytes_per_sec() / 1024.0 << " KB/s, "
                << "IOPS: " << disk.write_iops() << ", "
                << "Latency: " << disk.avg_write_latency_ms() << " ms" << std::endl;
      std::cout << "  Util: " << disk.util_percent() << "%, "
                << "IO_InProgress: " << disk.io_in_progress() << std::endl;
      std::cout << "  Reads: " << disk.reads() << ", "
                << "Writes: " << disk.writes() << ", "
                << "SectorsRead: " << disk.sectors_read() << ", "
                << "SectorsWritten: " << disk.sectors_written() << std::endl;
    }
  }
  
  // 软中断信息 - 所有 CPU 核心
  if (info.soft_irq_size() > 0) {
    std::cout << "\n--- SoftIRQ Info ---" << std::endl;
    for (int i = 0; i < info.soft_irq_size(); ++i) {
      const auto& sirq = info.soft_irq(i);
      std::cout << "[" << sirq.cpu() << "] "
                << "HI: " << sirq.hi() << ", "
                << "TIMER: " << sirq.timer() << ", "
                << "NET_TX: " << sirq.net_tx() << ", "
                << "NET_RX: " << sirq.net_rx() << ", "
                << "BLOCK: " << sirq.block() << ", "
                << "IRQ_POLL: " << sirq.irq_poll() << ", "
                << "TASKLET: " << sirq.tasklet() << ", "
                << "SCHED: " << sirq.sched() << ", "
                << "HRTIMER: " << sirq.hrtimer() << ", "
                << "RCU: " << sirq.rcu() << std::endl;
    }
  }
  
  std::cout << "========================================================\n" << std::endl;

//step 2 :  通过 gRPC 推送
  grpc::ClientContext context;       //ClientContext：当前 RPC 调用的上下文。
  google::protobuf::Empty response;  //esponse：服务端返回的响应对象。

  //Worker 主动调用 Manager 的 SetMonitorInfo 接口。Manager 接收到之后，就可以继续处理数据。
  //这里使用的是同步 Unary RPC。 客户端调用后会等待这次 RPC 返回结果。
  grpc::Status status = stub_->SetMonitorInfo(&context, info, &response);

  if (status.ok()) {
    std::cout << ">>> Pushed monitor data to " << manager_address_ << " successfully <<<" << std::endl;
    return true;
  } else {
    std::cerr << ">>> Push failed: " << status.error_message() << " <<<" << std::endl;
    return false;
  }
}

}  // namespace monitor
