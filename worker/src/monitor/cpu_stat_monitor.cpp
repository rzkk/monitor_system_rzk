#include "monitor/cpu_stat_monitor.h"
#include "monitor/monitor_structs.h"
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <cstring>
#include "monitor_info.grpc.pb.h"
#include "monitor_info.pb.h"

namespace monitor {
void CpuStatMonitor::UpdateOnce(monitor::proto::MonitorInfo* monitor_info) {
// 1 打开字符设备。
    int fd = open("/dev/cpu_stat_monitor", O_RDONLY);   //打开内核模块创建的字符设备。
    if (fd < 0) return;

//2 计算需要读取的结构体数组长度。 
    size_t stat_count = 128; // 假设最多128个CPU
    //cpu_stat :   CPU 使用率统计结构体 
    size_t stat_size = sizeof(struct cpu_stat) * stat_count;

//3 将内核共享内存映射到 Worker。
    /**
     *  使用 mmap       将内核中的数据映射到用户空间
     *  nullptr ：      由内核选择映射地址
     *  stat_size ：    映射长度
     *  PROT_READ	    用户空间只读
     *  MAP_SHARED	    共享映射
     *  fd	            设备文件描述符
     *  0	            偏移量
     */
    void* addr = mmap(nullptr, stat_size, PROT_READ, MAP_SHARED, fd, 0);
    if (addr == MAP_FAILED) {
        close(fd);
        return;
    }
//4 将映射地址转换为 CPU 统计结构体数组指针。
    struct cpu_stat* stats = static_cast<struct cpu_stat*>(addr);
    

    for (size_t i = 0; i < stat_count; ++i) {
        if (stats[i].cpu_name[0] == '\0') break;
        auto it = cpu_stat_map_.find(stats[i].cpu_name);
        if (it != cpu_stat_map_.end()) {
          struct CpuStat old = it->second;
          auto cpu_stat_msg = monitor_info->add_cpu_stat();
          // 计算总时间增量
          uint64_t new_cpu_total_time = stats[i].user + stats[i].system +
                                     stats[i].idle + stats[i].nice +
                                     stats[i].iowait + stats[i].irq +
                                     stats[i].softirq + stats[i].steal;
          uint64_t old_cpu_total_time = old.user + old.system + old.idle + old.nice +
                                     old.io_wait + old.irq + old.soft_irq +
                                     old.steal;
            // 计算忙碌时间增量
          uint64_t new_cpu_busy_time = stats[i].user + stats[i].system +
                                  stats[i].nice + stats[i].irq +
                                  stats[i].softirq + stats[i].steal;
          uint64_t old_cpu_busy_time = old.user + old.system + old.nice + old.irq +
                                  old.soft_irq + old.steal;
         // new_cpu_total_time - old_cpu_total_time ： 本次采样时间窗口内 CPU 各状态的累计增量总和。
          float cpu_percent = (double)(new_cpu_busy_time - old_cpu_busy_time) /
                              (new_cpu_total_time - old_cpu_total_time) * 100.00;
            
          float cpu_user_percent =(double) (stats[i].user - old.user) /
                                   (new_cpu_total_time - old_cpu_total_time) *100.00;
          float cpu_system_percent =(double) (stats[i].system - old.system) /
                                     (new_cpu_total_time - old_cpu_total_time) *100.00;
          float cpu_nice_percent = (double)(stats[i].nice - old.nice) /
                                   (new_cpu_total_time - old_cpu_total_time) *100.00;
          float cpu_idle_percent = (double)(stats[i].idle - old.idle) /
                                   (new_cpu_total_time - old_cpu_total_time) *100.00;
          float cpu_io_wait_percent = (double)(stats[i].iowait - old.io_wait) /
                                      (new_cpu_total_time - old_cpu_total_time) *100.00;
          float cpu_irq_percent =(double) (stats[i].irq - old.irq) /
                                  (new_cpu_total_time - old_cpu_total_time) *100.00;
          float cpu_soft_irq_percent =(double) (stats[i].softirq - old.soft_irq) /
                                       (new_cpu_total_time - old_cpu_total_time) *100.00;
          //计算结果写入 Protobuf 对象 ，后续由 MonitorPusher 统一发送给 Manager 
          cpu_stat_msg->set_cpu_name(stats[i].cpu_name);
          cpu_stat_msg->set_cpu_percent(cpu_percent);
          cpu_stat_msg->set_usr_percent(cpu_user_percent);
          cpu_stat_msg->set_system_percent(cpu_system_percent);
          cpu_stat_msg->set_nice_percent(cpu_nice_percent);
          cpu_stat_msg->set_idle_percent(cpu_idle_percent);
          cpu_stat_msg->set_io_wait_percent(cpu_io_wait_percent);
          cpu_stat_msg->set_irq_percent(cpu_irq_percent);
          cpu_stat_msg->set_soft_irq_percent(cpu_soft_irq_percent);
        }
        // 将内核结构体数据转换为内部 CpuStat 结构体
        // 加入 哈希表 ， 这里用的是  &  ： 这样真的不是 增加理解难度吗 ？？？/ 
        CpuStat& cached = cpu_stat_map_[stats[i].cpu_name];
        cached.cpu_name = stats[i].cpu_name;
        cached.user = stats[i].user;
        cached.nice = stats[i].nice;
        cached.system = stats[i].system;
        cached.idle = stats[i].idle;
        cached.io_wait = stats[i].iowait;
        cached.irq = stats[i].irq;
        cached.soft_irq = stats[i].softirq;
        cached.steal = stats[i].steal;
        cached.guest = stats[i].guest;
        cached.guest_nice = stats[i].guest_nice;
    }
    //mmap 建立了用户空间的映射关系 ， 使用完成后需要解除映射。
    //打开设备后获得的 fd 也需要关闭。
    munmap(addr, stat_size); //解除内存映射 
    close(fd); // 关闭文件描述符
    return;
}
}  // namespace monitor