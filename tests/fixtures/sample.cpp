// C++ sample
#include <iostream>
#include <vector>

class Greeter {
public:
    explicit Greeter(std::string name) : name_(std::move(name)) {}
    void greet() const {
        std::cout << "Hello, " << name_ << "!\n";
    }
private:
    std::string name_;
};

int main() {
    std::vector<int> nums = {1, 2, 3};
    auto total = 0;
    for (auto n : nums) total += n;
    Greeter g("world");
    g.greet();
    return total > 0 ? 0 : 1;
}
