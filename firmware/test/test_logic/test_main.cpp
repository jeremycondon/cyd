#include <unity.h>

#include <string>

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
  return UNITY_END();
}
