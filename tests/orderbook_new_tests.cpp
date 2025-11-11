#include <gtest/gtest.h>
#include "orderbook_1_map.hpp"
#include "orderbook_2_vector.hpp"
#include "orderbook_3_vector_reversed.hpp"
#include "orderbook_4_vector_branchless.hpp"
#include "orderbook_5_vector_likely.hpp"
#include "orderbook_6_vector_linear.hpp"

template<typename OrderbookType>
class OrderbookTest : public ::testing::Test {
protected:
    OrderbookType ob{"TEST"};
};

using OrderbookTypes = ::testing::Types<
    Orderbook1Map,
    Orderbook2Vector,
    Orderbook3VectorReversed,
    Orderbook4VectorBranchless,
    Orderbook5VectorLikely,
    Orderbook6VectorLinear
>;

TYPED_TEST_SUITE(OrderbookTest, OrderbookTypes);

TYPED_TEST(OrderbookTest, AddOrder) {
    this->ob.addOrder(Side::Bid, 10000, 100);
    this->ob.addOrder(Side::Ask, 10050, 200);
}

TYPED_TEST(OrderbookTest, ModifyOrder) {
    this->ob.addOrder(Side::Bid, 10000, 100);
    this->ob.modifyOrder(Side::Bid, 10000, 200);
}

TYPED_TEST(OrderbookTest, DeleteOrder) {
    this->ob.addOrder(Side::Bid, 10000, 100);
    this->ob.deleteOrder(Side::Bid, 10000);
}

TYPED_TEST(OrderbookTest, MultipleOperations) {
    this->ob.addOrder(Side::Bid, 10000, 100);
    this->ob.addOrder(Side::Bid, 10010, 150);
    this->ob.modifyOrder(Side::Bid, 10000, 200);
    this->ob.deleteOrder(Side::Bid, 10010);
}
