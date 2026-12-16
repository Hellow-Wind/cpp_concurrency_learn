# `std::mutex` 与数据竞争

## 在 RMUC 视觉里的位置

当多个线程同时处理一个数据时，可能会发生数据竞争，这时候我们就需要使用 `std::mutex` 对内存进行保护。

## 为什么需要加锁

先来看一个例子：

```cpp
#include <iostream>
#include <thread>

int counter = 0;

void add(){
    for(int i=0;i<100000;++i){
        ++counter;
    }
}

int main(){
    std::thread t1(add);
    std::thread t2(add);
    t1.join();
    t2.join();
    std::cout << "counter = " << counter << '\n';
    return 0;
}
```
编译运行程序，我们发现每次输出的结果都不同且小于等于 200000 ，这是由于两个线程冲突导致的。

这种冲突源于当一个线程读取数据需要传给cpu计算再写入内存，在读取之后写入之前如果另一个线程修改了这个数据，那么第二个线程的操作又会被第一个线程的写入覆盖。

>但要注意，有时候结果正好是 200000——这不代表代码没问题，只代表这一次两个线程的三步恰好没交错。

```text
counter = 0
...
counter = 66
t1 读取 66
t2 读取 66        ← 关键：t2 在 t1 写入之前读
t1 写入 67
t2 写入 67
counter = 67      ← 两次自增，只加了一次
...
```

可以看到两次 `counter` 的自增最后只有一次的效果。

ThreadSanitizer（简称 TSan）是一个用来检测 C/C++ 程序中数据竞争（data race）的工具。我们可以用以下方式编译来测试数据竞争。

在终端输入代码编译运行程序：

```text
g++ -std=c++17 -pthread -fsanitize=thread race1.cpp -o race1
./race1
```

你会发现跳出来一万行报错，我们直接看有用的信息：

```text
WARNING: ThreadSanitizer: data race
  Read of size 4 at 0x... by thread T2:
    #0 add()
    ...
  Previous write of size 4 at 0x... by thread T1:
    #0 add()
    ...
  Location is global 'counter' of size 4
  ...
SUMMARY: ThreadSanitizer: data race in add()
```

简单来讲 TSan 指出 T2 在 `add()` 里读 `counter`、T1 在 `add()` 里写 `counter`，两者无同步，构成数据竞争。

>那一大串 `#0 #1 #2...` 和你的 bug 无关，TSan 只是把完整链路列出来供排查

## 通过 `std::mutex` 保护数据

在原来的基础上，我们在 `add()` 函数里给数据上锁：

```cpp
#include <mutex>

std::mutex mtx;

void add(){
    for(int i=0;i<100000;++i){
        std::lock_guard<std::mutex> lock(mtx);
        ++counter;
    }
}
```

`std::lock_guard` 构造时调用 `mtx.lock()`，析构时调用 `mtx.unlock()`；模板参数 `<std::mutex>` 告诉它“我要管的是一个 `std::mutex` 类型的锁”；它本身不拥有锁，只持有 `mtx` 的引用；底层思想是 RAII，即靠“栈对象离开作用域必析构”这条语言保证，把解锁绑定到生命周期上，从而杜绝忘记解锁导致的死锁。

再次用 TSan 检查 bug，我们发现这次没有报错，程序正常运行且输出为 200000。不加锁时 200000 是狗运，因为 TSan 照样报竞争；加锁后 200000 是必然，因为 TSan 不再报错，锁把读—改—写包成了不可分割的整体。

## 锁的粒度

锁放在循环内，每次只保护一次 `++counter`，两个线程能交替推进。

若把 `lock_guard` 移到循环外，一个线程独占十万次自增，另一个全程等待——结果对，但并行度归零。锁的范围要刚好覆盖共享数据的操作，多一分浪费，少一分出错。

```cpp
void add(){
    std::lock_guard<std::mutex> lock(mtx);
    for(int i=0;i<100000;++i){
        ++counter;
    }
}
```
>锁的作用范围是由作用域决定的，第二个线程会在第一个线程的锁解开再操作，也就是说上面这个代码两个线程的 `add()` 会退化成串行。