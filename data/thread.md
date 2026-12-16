# `std::thread` 基础：构造即启动

## 在 RMUC 视觉里的位置

在我们进行传图的时候，单一的线程往往会增加延迟，这对连续瞄准射击并不有利，我们需要通过分线程来降低延迟。

## `std::thread` 的构造与析构

```cpp
#include <thread>
void worker(int id);
int main(){
    std::thread t(worker, 1);
    t.join();
}
```

我们用 `std::thread` 构造线程，构造后线程即开始运转。

类成员函数 `join()` 保证等到了它结束再进行程序的下一步运行。当 `join()` 返回时，被等线程在结束前做的所有内存写操作，对调用 `join()` 的线程（这里是 main）都是可见的。就像你写完白板后，强行把队友的摄像头刷新一遍，确保他看到最新内容。

> `std::thread` 对象析构时，若仍处于 joinable 状态（既没 join 也没 detach），标准库会调用 `std::terminate` 终止整个程序。

```cpp
t.detach();
```

`detach()` 也是一个类成员函数，`join()` 会等待线程结束再退出，而 `detach()` 后线程与 `std::thread` 对象脱钩，其结束时机与资源回收由实现管理；进程退出不会等待它，它可能被中途终止。`detach()` 后调用方无法保证线程何时结束。若线程引用了调用方栈上的对象（比如帧队列），调用方先返回就会让线程访问已析构对象，未定义行为。所以帧队列一律用 `join()`。

> `detach` 之后 `return 0` 不再等待 worker 跑完，程序可能在线程执行到一半时退出。

## 双(多)线程

```cpp
#include <iostream>
#include <thread>
#include <chrono>

void worker(int id){
    for(int i=0;i<3;++i){
        std::cout << "worker:" << id << " 第" << i << "次\n";
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}

int main(){
    std::thread t1(worker,1);
    std::thread t2(worker,2);
    std::cout << "等待\n";
    t1.join();
    t2.join();
    std::cout << "结束\n";
    return 0;
}
```

## 过程

编译运行上面的代码，观察输出：

```text
等待
worker:1 第0次
worker:2 第0次
worker:1 第1次
worker:2 第1次
worker:1 第2次
worker:2 第2次
结束
```

构造线程后 t1 与 t2 开始工作，与主函数并发运行，此时两个 worker 线程和 main 里的 `std::cout` 会并发运行。

main 与两个 worker 线程并发运行，输出顺序由调度器决定：可能交替，也可能一个线程连续打印完再轮到另一个。交替不是保证，只是常见现象。

> "等待"出现在最前面，是这一次调度让 main 先跑到了这一行。它的位置不固定。这正是 main 与 worker 无顺序保证的直接证据。

但是你还可能会看到这样的输出：

```text
等待
worker:1 第0次
worker:2 第0次
worker:worker:21 第1次
第1次
worker:1 第2次
worker:2 第2次
结束
```

这是因为两个线程同时往 `std::cout` 写，每一次 `<<` 是一个独立的函数调用，两个线程的 `<<` 交错调用导致了穿插。所以不会出现 `worker:` 这个字符串的割裂，而是不同字符串的穿插。

> 由于 `join()` 了线程，所以会等待线程结束再进入"结束"的输出。