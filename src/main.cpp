// Interactive command-line front end for the order book.
//
//   BUY <id> <qty> <price>       limit buy
//   SELL <id> <qty> <price>      limit sell
//   IOC BUY|SELL <id> <qty> <price>
//   MARKET BUY|SELL <id> <qty>
//   CANCEL <id>
//   REDUCE <id> <qty>
//   BOOK [depth]
//   QUIT

#include "orderbook/OrderBook.hpp"

#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

namespace {

void printTrades(const ob::AddResult& result) {
    for (const ob::Trade& t : result.trades) {
        std::cout << "TRADE buy=" << t.buyId << " sell=" << t.sellId << " qty=" << t.quantity
                  << " price=" << t.price << '\n';
    }
    if (!result.accepted()) {
        std::cout << "REJECTED\n";
    } else if (result.restingQuantity > 0) {
        std::cout << "RESTING qty=" << result.restingQuantity << '\n';
    }
}

void printBook(const ob::OrderBook& book, std::size_t depth) {
    const auto asks = book.askLevels(depth);
    std::cout << "---------- ASKS ----------\n";
    for (auto it = asks.rbegin(); it != asks.rend(); ++it) {
        std::cout << std::setw(10) << it->price << std::setw(10) << it->quantity << "  ("
                  << it->orders << ")\n";
    }
    std::cout << "---------- BIDS ----------\n";
    for (const auto& level : book.bidLevels(depth)) {
        std::cout << std::setw(10) << level.price << std::setw(10) << level.quantity << "  ("
                  << level.orders << ")\n";
    }
    if (const auto spread = book.spread()) {
        std::cout << "spread=" << *spread << '\n';
    }
}

bool parseSide(const std::string& word, ob::Side& side) {
    if (word == "BUY") { side = ob::Side::Buy; return true; }
    if (word == "SELL") { side = ob::Side::Sell; return true; }
    return false;
}

}  // namespace

int main() {
    ob::OrderBook book;
    std::string line;

    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::string command;
        if (!(in >> command) || command.starts_with('#')) {
            continue;
        }

        ob::Order order;
        std::string sideWord;
        bool ok = true;

        if (command == "BUY" || command == "SELL") {
            parseSide(command, order.side);
            ok = static_cast<bool>(in >> order.id >> order.quantity >> order.price);
            if (ok) printTrades(book.add(order));
        } else if (command == "IOC") {
            order.type = ob::OrderType::ImmediateOrCancel;
            ok = (in >> sideWord) && parseSide(sideWord, order.side) &&
                 (in >> order.id >> order.quantity >> order.price);
            if (ok) printTrades(book.add(order));
        } else if (command == "MARKET") {
            order.type = ob::OrderType::Market;
            ok = (in >> sideWord) && parseSide(sideWord, order.side) &&
                 (in >> order.id >> order.quantity);
            if (ok) printTrades(book.add(order));
        } else if (command == "CANCEL") {
            ob::OrderId id{};
            ok = static_cast<bool>(in >> id);
            if (ok) std::cout << (book.cancel(id) ? "CANCELLED\n" : "NOT FOUND\n");
        } else if (command == "REDUCE") {
            ob::OrderId id{};
            ob::Quantity qty{};
            ok = static_cast<bool>(in >> id >> qty);
            if (ok) std::cout << (book.reduce(id, qty) ? "REDUCED\n" : "NOT REDUCED\n");
        } else if (command == "BOOK") {
            std::size_t depth = 5;
            in >> depth;
            printBook(book, depth);
        } else if (command == "QUIT") {
            break;
        } else {
            ok = false;
        }

        if (!ok) {
            std::cout << "ERROR could not parse: " << line << '\n';
        }
    }
    return 0;
}
