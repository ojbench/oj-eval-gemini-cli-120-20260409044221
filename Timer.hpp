#pragma once

#include "Task.hpp"
#include <vector>
// 你不可以添加任何头文件

class TaskNode {
    friend class TimingWheel;
    friend class Timer;
public:
    TaskNode(Task* task) : task(task), next(nullptr), prev(nullptr), time(0), wheel(nullptr), slot(0) {}

private:
    Task* task; // 需要触发的任务，你无需关心其内存管理
    TaskNode* next, *prev; // 双向链表，你可以按你自己的想法修改
    size_t time; // 任务距离触发的时间，可以参考示例中的伪代码
    
    class TimingWheel* wheel;
    size_t slot;
};

class TimingWheel {
    friend class Timer;
public:
    TimingWheel(size_t size, size_t interval) : size(size), interval(interval), current_slot(0) {
        slots = new TaskNode*[size];
        for (size_t i = 0; i < size; ++i) slots[i] = nullptr;
    }
    ~TimingWheel() {
        for (size_t i = 0; i < size; ++i) {
            TaskNode* curr = slots[i];
            while (curr) {
                TaskNode* next = curr->next;
                delete curr;
                curr = next;
            }
        }
        delete[] slots;
    }
    
    void addNode(size_t slot, TaskNode* node) {
        node->next = slots[slot];
        node->prev = nullptr;
        if (slots[slot]) slots[slot]->prev = node;
        slots[slot] = node;
        node->wheel = this;
        node->slot = slot;
    }
    
    void removeNode(TaskNode* node) {
        if (node->prev) node->prev->next = node->next;
        else slots[node->slot] = node->next;
        if (node->next) node->next->prev = node->prev;
        node->next = node->prev = nullptr;
        node->wheel = nullptr;
    }
    
private:
    const size_t size, interval; // 时间轮的大小，以及每个槽位代表的时间间隔
    size_t current_slot = 0; // 当前指向的槽位
    TaskNode** slots;
};

class Timer {
public:    
    // 不需要考虑拷贝构造和赋值运算符
    Timer(const Timer&) = delete;
    Timer& operator=(const Timer&) = delete;
    Timer(Timer&&) = delete;
    Timer& operator=(Timer&&) = delete;

    Timer() {
        sec_wheel = new TimingWheel(60, 1);
        min_wheel = new TimingWheel(60, 60);
        hour_wheel = new TimingWheel(24, 3600);
    }

    ~Timer() {
        delete sec_wheel;
        delete min_wheel;
        delete hour_wheel;
    }

    // 添加一个任务，并且返回指向该任务对应的 TaskNode 的指针。    
    TaskNode* addTask(Task* task) {
        TaskNode* node = new TaskNode(task);
        node->time = task->getFirstInterval();
        insertToWheel(sec_wheel, node);
        return node;
    }

    // 通过指向 TaskNode 的指针取消一个任务，将其从时间轮上移除。
    void cancelTask(TaskNode *p) {
        if (p && p->wheel) {
            p->wheel->removeNode(p);
            delete p;
        }
    }

    // 最低时间轮前进一格，返回在此时刻需要执行的任务列表，无需关心列表中的任务顺序。需要注意时间轮的进位。
    std::vector<Task*> tick() {
        std::vector<Task*> triggered;
        
        sec_wheel->current_slot = (sec_wheel->current_slot + 1) % 60;
        if (sec_wheel->current_slot == 0) {
            min_wheel->current_slot = (min_wheel->current_slot + 1) % 60;
            if (min_wheel->current_slot == 0) {
                hour_wheel->current_slot = (hour_wheel->current_slot + 1) % 24;
                
                TaskNode* curr = hour_wheel->slots[hour_wheel->current_slot];
                hour_wheel->slots[hour_wheel->current_slot] = nullptr;
                while (curr) {
                    TaskNode* next = curr->next;
                    curr->next = curr->prev = nullptr;
                    curr->wheel = nullptr;
                    curr->time %= 3600;
                    insertToWheel(min_wheel, curr);
                    curr = next;
                }
            }
            
            TaskNode* curr = min_wheel->slots[min_wheel->current_slot];
            min_wheel->slots[min_wheel->current_slot] = nullptr;
            while (curr) {
                TaskNode* next = curr->next;
                curr->next = curr->prev = nullptr;
                curr->wheel = nullptr;
                curr->time %= 60;
                insertToWheel(sec_wheel, curr);
                curr = next;
            }
        }
        
        TaskNode* curr = sec_wheel->slots[sec_wheel->current_slot];
        sec_wheel->slots[sec_wheel->current_slot] = nullptr;
        while (curr) {
            TaskNode* next = curr->next;
            curr->next = curr->prev = nullptr;
            curr->wheel = nullptr;
            
            triggered.push_back(curr->task);
            
            size_t period = curr->task->getPeriod();
            if (period > 0) {
                curr->time = period;
                insertToWheel(sec_wheel, curr);
            } else {
                delete curr;
            }
            
            curr = next;
        }
        
        return triggered;
    }

private:
    TimingWheel* sec_wheel;
    TimingWheel* min_wheel;
    TimingWheel* hour_wheel;
    
    void insertToWheel(TimingWheel* wheel, TaskNode* node) {
        size_t time = node->time;
        size_t ticks = time / wheel->interval;
        if (ticks <= wheel->size) {
            size_t target = (wheel->current_slot + ticks) % wheel->size;
            wheel->addNode(target, node);
        } else {
            node->time = time + wheel->current_slot * wheel->interval;
            if (wheel == sec_wheel) {
                insertToWheel(min_wheel, node);
            } else if (wheel == min_wheel) {
                insertToWheel(hour_wheel, node);
            } else {
                delete node;
            }
        }
    }
};