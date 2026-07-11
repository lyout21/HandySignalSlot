#include "Signal.hpp"

#include <atomic>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

using namespace HandySignalSlot;

namespace {

void expect(bool condition, const char *message)
{
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

struct Receiver : Trackable {
    std::atomic<int> calls{0};

    void onSignal(int value)
    {
        calls.fetch_add(value, std::memory_order_relaxed);
    }
};

struct ThreadPoolReceiver {
    int value = 0;

    void setValue(int newValue)
    {
        value = newValue;
    }
};

void test_shared_ptr_connection_is_cleaned_after_object_expiry()
{
    Signal<int> signal;
    auto receiver = std::make_shared<Receiver>();
    signal.connect(receiver, &Receiver::onSignal);

    receiver.reset();

    expect(signal.connectionCount() == 0,
           "expired shared_ptr connection should be removed by connectionCount");
}

void test_emit_cleans_expired_connection()
{
    Signal<int> signal;
    auto receiver = std::make_shared<Receiver>();
    signal.connect(receiver, &Receiver::onSignal);

    receiver.reset();
    signal.emit(1);

    expect(signal.connectionCount() == 0,
           "emit should remove expired connections");
}

void test_raw_trackable_requires_shared_ownership()
{
    Signal<int> signal;
    Receiver receiver;

    auto connection = signal.connect(&receiver, &Receiver::onSignal);

    expect(!connection.isValid(),
           "raw Trackable connection should require shared ownership");
}

void test_raw_trackable_pointer_uses_shared_lifetime_when_managed()
{
    Signal<int> signal;
    auto receiver = std::make_shared<Receiver>();

    auto connection = signal.connect(receiver.get(), &Receiver::onSignal);
    expect(connection.connected(),
           "raw Trackable pointer should work when its object is shared-owned");

    signal.emit(1);
    expect(receiver->calls.load(std::memory_order_relaxed) == 1,
           "shared-owned raw Trackable connection should invoke the slot");

    receiver.reset();
    signal.emit(1);
    expect(signal.connectionCount() == 0,
           "shared-owned raw Trackable connection should expire safely");
}

void test_thread_pool_member_function_accepts_lvalue()
{
    ThreadPool pool(1);
    ThreadPoolReceiver receiver;
    int value = 42;

    auto future = pool.enqueue(&receiver, &ThreadPoolReceiver::setValue, value);
    future.get();

    expect(receiver.value == value,
           "ThreadPool member function should accept lvalue arguments");
}

void test_closed_thread_pool_is_logged()
{
    Signal<int> signal;
    auto pool = std::make_shared<ThreadPool>(1);
    signal.connect([](int) {}, ConnectionType::ThreadPool, pool);

    pool->shutdown();
    pool->wait();

    std::ostringstream captured;
    auto *oldBuffer = std::clog.rdbuf(captured.rdbuf());
    signal.emit(1);
    std::clog.rdbuf(oldBuffer);

    expect(captured.str().find("ThreadPool") != std::string::npos,
           "closed ThreadPool delivery should write a diagnostic log");
}

} // namespace

int main()
{
    test_shared_ptr_connection_is_cleaned_after_object_expiry();
    test_emit_cleans_expired_connection();
    test_raw_trackable_requires_shared_ownership();
    test_raw_trackable_pointer_uses_shared_lifetime_when_managed();
    test_thread_pool_member_function_accepts_lvalue();
    test_closed_thread_pool_is_logged();

    std::cout << "HandySignalSlot regression tests passed\n";
    return 0;
}
