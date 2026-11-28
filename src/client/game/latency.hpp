#pragma once
#include <cstdint>
#include <vector>
namespace internal_client::latency {
struct Endpoint {std::uint32_t address{};unsigned port{};};
std::uint32_t choose_endpoint(const std::vector<Endpoint>&);
struct Sample {bool valid{};double milliseconds{};std::uint32_t address{};std::uint64_t tick{};bool tcp{};};
void start();void stop();Sample current();
}
