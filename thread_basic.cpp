#include<iostream>
#include<thread>
#include<chrono>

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
//