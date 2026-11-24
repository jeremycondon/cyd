#include <unity.h>

#include <string>

#include "net_policy.hpp"
#include "ota_trial.hpp"
#include "settings.hpp"

void setUp() {}
void tearDown() {}

void test_wifi_enough_without_feed(){ TEST_ASSERT_TRUE(ota_trial(0,5000,true,false,false)==Trial::Accept); }
void test_feed_ok_accepts(){ TEST_ASSERT_TRUE(ota_trial(0,5000,true,true,true)==Trial::Accept); }
void test_waits_for_feed(){ TEST_ASSERT_TRUE(ota_trial(0,599999,true,true,false)==Trial::Waiting); }
void test_bridge_outage_accepts_on_wifi(){ TEST_ASSERT_TRUE(ota_trial(0,600000,true,true,false)==Trial::Accept); }
void test_no_wifi_rejects(){ TEST_ASSERT_TRUE(ota_trial(0,600000,false,true,false)==Trial::Reject); }
void test_no_wifi_waits_first(){ TEST_ASSERT_TRUE(ota_trial(0,599999,false,false,false)==Trial::Waiting); }
void test_wraparound(){ TEST_ASSERT_TRUE(ota_trial(0xFFFFFF00u,0x100u,false,false,false)==Trial::Waiting); }
void test_names(){ TEST_ASSERT_TRUE(valid_device_name("rack-1")); TEST_ASSERT_FALSE(valid_device_name("")); TEST_ASSERT_FALSE(valid_device_name("Rack 1")); TEST_ASSERT_FALSE(valid_device_name(std::string(33,'a'))); }
void test_urls(){ TEST_ASSERT_TRUE(valid_bridge_url("")); TEST_ASSERT_TRUE(valid_bridge_url("http://host:8080")); TEST_ASSERT_FALSE(valid_bridge_url("ftp://x")); }

// net_step(connected, portal_open, has_saved_wifi, ms_since_last_attempt)
void test_net_connected_does_nothing(){ TEST_ASSERT_TRUE(net_step(true,false,true,999999)==NetAction::None); }
void test_net_portal_open_is_left_alone(){ TEST_ASSERT_TRUE(net_step(false,true,true,999999)==NetAction::None); }
void test_net_retries_after_30s(){ TEST_ASSERT_TRUE(net_step(false,false,true,30000)==NetAction::Retry); }
void test_net_waits_before_30s(){ TEST_ASSERT_TRUE(net_step(false,false,true,29999)==NetAction::None); }
void test_net_no_saved_wifi_reopens_portal(){ TEST_ASSERT_TRUE(net_step(false,false,false,0)==NetAction::OpenPortal); }

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_wifi_enough_without_feed);
  RUN_TEST(test_feed_ok_accepts);
  RUN_TEST(test_waits_for_feed);
  RUN_TEST(test_bridge_outage_accepts_on_wifi);
  RUN_TEST(test_no_wifi_rejects);
  RUN_TEST(test_no_wifi_waits_first);
  RUN_TEST(test_wraparound);
  RUN_TEST(test_names);
  RUN_TEST(test_urls);
  RUN_TEST(test_net_connected_does_nothing);
  RUN_TEST(test_net_portal_open_is_left_alone);
  RUN_TEST(test_net_retries_after_30s);
  RUN_TEST(test_net_waits_before_30s);
  RUN_TEST(test_net_no_saved_wifi_reopens_portal);
  return UNITY_END();
}
