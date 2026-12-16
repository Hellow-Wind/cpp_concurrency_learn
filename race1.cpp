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