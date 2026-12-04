#include <unity.h>

#include <cstring>
#include <string>

#include "claude_notify.hpp"
#include "feed_parse.hpp"
#include "model.hpp"
#include "nav.hpp"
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
void test_tidy_name(){ TEST_ASSERT_EQUAL_STRING("rack-2",tidy_device_name(" Rack 2 ").c_str()); TEST_ASSERT_EQUAL_STRING("desk",tidy_device_name("desk").c_str()); TEST_ASSERT_EQUAL_STRING("",tidy_device_name("  ").c_str()); }
void test_urls(){ TEST_ASSERT_TRUE(valid_bridge_url("")); TEST_ASSERT_TRUE(valid_bridge_url("http://host:8080")); TEST_ASSERT_FALSE(valid_bridge_url("ftp://x")); TEST_ASSERT_FALSE(valid_bridge_url("https://x")); }

// net_step(connected, portal_open, has_saved_wifi, ms_since_last_attempt)
void test_net_connected_does_nothing(){ TEST_ASSERT_TRUE(net_step(true,false,true,999999)==NetAction::None); }
void test_net_portal_open_is_left_alone(){ TEST_ASSERT_TRUE(net_step(false,true,true,999999)==NetAction::None); }
void test_net_retries_after_30s(){ TEST_ASSERT_TRUE(net_step(false,false,true,30000)==NetAction::Retry); }
void test_net_waits_before_30s(){ TEST_ASSERT_TRUE(net_step(false,false,true,29999)==NetAction::None); }
void test_net_no_saved_wifi_reopens_portal(){ TEST_ASSERT_TRUE(net_step(false,false,false,0)==NetAction::OpenPortal); }

static const char* kFeed = R"({"v":1,"ok":true,"host":"tank","cpu":34.2,"mem":null,"load1":0.8,"uptime_s":1209600,
"disks":[{"mount":"/","pct":71.0}],"net":{"rx_bps":1200000,"tx_bps":80000},"disk_io":{"read_bps":5000,"write_bps":null},
"trend":{"cpu":[12.0,null],"mem":[60.0],"rx":[1],"tx":[2,3],"read":[4],"write":[5]},"alerts":[{"screen":"disks","sev":"crit","text":"/data 96%"}]})";
static bool parse(const std::string& s, Model& m) { return parse_feed(s.data(), s.size(), m); }
static std::string swapped(const char* a, const char* b) { std::string s = kFeed; return s.replace(s.find(a), strlen(a), b); }

void test_feed_parses(){ Model m; TEST_ASSERT_TRUE(parse(kFeed,m)); TEST_ASSERT_EQUAL_STRING("tank",m.host.c_str()); TEST_ASSERT_EQUAL_FLOAT(34.2f,*m.cpu); TEST_ASSERT_EQUAL(1,m.disks.size()); TEST_ASSERT_EQUAL_FLOAT(71.0f,m.disks[0].pct); TEST_ASSERT_EQUAL(2,m.trend_cpu.size()); TEST_ASSERT_TRUE(m.alerts[0].crit); }
void test_feed_io(){ Model m; parse(kFeed,m); TEST_ASSERT_EQUAL_FLOAT(5000.f,*m.read_bps); TEST_ASSERT_FALSE(m.write_bps.has_value()); TEST_ASSERT_EQUAL(2,m.trend_tx.size()); TEST_ASSERT_EQUAL_FLOAT(5.f,*m.trend_write[0]); }
void test_feed_null_is_empty(){ Model m; parse(kFeed,m); TEST_ASSERT_FALSE(m.mem.has_value()); TEST_ASSERT_FALSE(m.trend_cpu[1].has_value()); }
static void rejects(const std::string& s){ Model m; m.host="old"; TEST_ASSERT_FALSE(parse(s,m)); TEST_ASSERT_EQUAL_STRING("old",m.host.c_str()); }
void test_feed_rejects_wrong_version(){ rejects(swapped("\"v\":1","\"v\":2")); }
void test_feed_rejects_not_ok(){ rejects(swapped("\"ok\":true","\"ok\":false")); }
void test_feed_rejects_truncated(){ std::string s=kFeed; rejects(s.substr(0,s.size()/2)); }
void test_feed_rejects_oversize(){ std::string s=kFeed; s.resize(8193,' '); rejects(s); }
void test_stale(){ TEST_ASSERT_FALSE(is_stale(59999,0)); TEST_ASSERT_TRUE(is_stale(60000,0)); TEST_ASSERT_FALSE(is_stale(0x100u,0xFFFFFF00u)); }

static Nav nav3(bool cycle=true){ return Nav({"overview","server","disks"},cycle); }
static const std::vector<Alert> kNone;
void test_nav_cycles_every_10s(){ Nav n=nav3(); TEST_ASSERT_EQUAL(0,n.tick(0,kNone)); TEST_ASSERT_EQUAL(0,n.tick(9999,kNone)); TEST_ASSERT_EQUAL(1,n.tick(10000,kNone)); TEST_ASSERT_EQUAL(2,n.tick(20000,kNone)); TEST_ASSERT_EQUAL(0,n.tick(30000,kNone)); }
void test_nav_wraparound(){ Nav n=nav3(); n.tick(0xFFFFF000u,kNone); TEST_ASSERT_EQUAL(0,n.tick(0x100u,kNone)); TEST_ASSERT_EQUAL(1,n.tick(10000u,kNone)); }
void test_nav_tap_advances_then_pauses_60s(){ Nav n=nav3(); n.tick(0,kNone); n.tap(1000); TEST_ASSERT_EQUAL(1,n.tick(60999,kNone)); TEST_ASSERT_EQUAL(2,n.tick(61000,kNone)); TEST_ASSERT_EQUAL(0,n.tick(71000,kNone)); }
void test_nav_crit_beats_warn(){ Nav n=nav3(); std::vector<Alert> a{{"server",false,"w"},{"disks",true,"c"}}; TEST_ASSERT_EQUAL(2,n.tick(0,a)); TEST_ASSERT_EQUAL(2,n.tick(500000,a)); }
void test_nav_tap_releases_alert_until_it_clears(){ Nav n=nav3(); std::vector<Alert> a{{"disks",true,"/ 96%"}}; n.tick(0,a); n.tap(1000); a[0].text="/ 97%"; TEST_ASSERT_EQUAL(0,n.tick(2000,a)); n.tick(3000,kNone); TEST_ASSERT_EQUAL(2,n.tick(4000,a)); }
void test_nav_escalation_recaptures(){ Nav n=nav3(); std::vector<Alert> w{{"disks",false,"x"}}, c{{"disks",true,"x"}}; n.tick(0,w); n.tap(1000); TEST_ASSERT_EQUAL(0,n.tick(2000,w)); TEST_ASSERT_EQUAL(2,n.tick(3000,c)); }
void test_nav_ignores_alert_for_unknown_screen(){ Nav n=nav3(); std::vector<Alert> a{{"gone",true,"x"}}; TEST_ASSERT_EQUAL(0,n.tick(0,a)); }
void test_nav_without_auto_cycle_stays(){ Nav n=nav3(false); n.tick(0,kNone); TEST_ASSERT_EQUAL(0,n.tick(500000,kNone)); }

void test_feed_claude(){ Model m; parse(kFeed,m); TEST_ASSERT_FALSE(m.claude.has_value());
  TEST_ASSERT_TRUE(parse(swapped("\"v\":1","\"v\":1,\"claude\":{\"state\":\"running\",\"running\":2,\"waiting\":0,\"five_pct\":42,\"five_reset_s\":60,\"week_pct\":null}"),m));
  TEST_ASSERT_EQUAL_STRING("running",m.claude->state.c_str()); TEST_ASSERT_EQUAL(2,m.claude->running); TEST_ASSERT_EQUAL_FLOAT(42.f,*m.claude->five_pct); TEST_ASSERT_FALSE(m.claude->week_pct.has_value()); }
void test_feed_disk_sub(){ Model m; parse(swapped("\"pct\":71.0","\"pct\":71.0,\"sub\":true"),m); TEST_ASSERT_TRUE(m.disks[0].sub); }
void test_feed_dns(){ Model m; TEST_ASSERT_TRUE(parse(swapped("\"v\":1","\"v\":1,\"dns\":[{\"name\":\"dns1\",\"up\":true,\"cached_ms\":1.3,\"blocked_pct\":null,\"qps\":2.8,\"upstream_ms\":12,\"trend_qps\":[1,null]}]"),m));
  TEST_ASSERT_EQUAL(1,m.dns.size()); const DnsServer& d=m.dns[0]; TEST_ASSERT_EQUAL_STRING("dns1",d.name.c_str()); TEST_ASSERT_TRUE(d.up);
  TEST_ASSERT_EQUAL_FLOAT(1.3f,*d.cached_ms); TEST_ASSERT_FALSE(d.blocked_pct.has_value()); TEST_ASSERT_EQUAL_FLOAT(2.8f,*d.qps); TEST_ASSERT_EQUAL_FLOAT(12.f,*d.upstream_ms);
  TEST_ASSERT_EQUAL(2,d.trend_qps.size()); TEST_ASSERT_FALSE(d.trend_qps[1].has_value());
  TEST_ASSERT_TRUE(parse(kFeed,m)); TEST_ASSERT_TRUE(m.dns.empty()); }
void test_nav_manual_ignores_alerts(){ Nav n=nav3(false); std::vector<Alert> a{{"disks",true,"x"}}; TEST_ASSERT_EQUAL(0,n.tick(0,a)); n.tap(1); TEST_ASSERT_EQUAL(1,n.tick(99999,a)); }

static Claude cl(int running,int waiting){ Claude c; c.running=running; c.waiting=waiting; return c; }
#define IS(want,got) TEST_ASSERT_TRUE(Notice::want==(got))
void test_notice_quiet_at_start(){ ClaudeNotifier n; IS(None,n.tick(0,cl(0,0))); IS(None,n.tick(1,cl(1,0))); }
void test_notice_finished_for_60s(){ ClaudeNotifier n; n.tick(0,cl(1,0)); IS(Finished,n.tick(10,cl(0,0))); IS(Finished,n.tick(60009,cl(0,0))); IS(None,n.tick(60010,cl(0,0))); }
void test_notice_finished_clears_when_work_resumes(){ ClaudeNotifier n; n.tick(0,cl(1,0)); n.tick(1,cl(0,0)); IS(None,n.tick(2,cl(1,0))); }
void test_notice_waiting_until_answered(){ ClaudeNotifier n; n.tick(0,cl(1,0)); IS(Waiting,n.tick(1,cl(0,1))); IS(Waiting,n.tick(999999,cl(0,1))); IS(None,n.tick(1000000,cl(1,0))); }
void test_notice_dismiss(){ ClaudeNotifier n; n.tick(0,cl(1,0)); n.tick(1,cl(0,1)); n.dismiss(); IS(None,n.tick(2,cl(0,1))); IS(Waiting,n.tick(3,cl(0,2))); }
void test_notice_one_of_two_finishes(){ ClaudeNotifier n; n.tick(0,cl(2,0)); IS(Finished,n.tick(1,cl(1,0))); n.dismiss(); IS(None,n.tick(2,cl(1,0))); }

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
  RUN_TEST(test_tidy_name);
  RUN_TEST(test_urls);
  RUN_TEST(test_net_connected_does_nothing);
  RUN_TEST(test_net_portal_open_is_left_alone);
  RUN_TEST(test_net_retries_after_30s);
  RUN_TEST(test_net_waits_before_30s);
  RUN_TEST(test_net_no_saved_wifi_reopens_portal);
  RUN_TEST(test_feed_parses);
  RUN_TEST(test_feed_io);
  RUN_TEST(test_feed_null_is_empty);
  RUN_TEST(test_feed_rejects_wrong_version);
  RUN_TEST(test_feed_rejects_not_ok);
  RUN_TEST(test_feed_rejects_truncated);
  RUN_TEST(test_feed_rejects_oversize);
  RUN_TEST(test_stale);
  RUN_TEST(test_nav_cycles_every_10s);
  RUN_TEST(test_nav_wraparound);
  RUN_TEST(test_nav_tap_advances_then_pauses_60s);
  RUN_TEST(test_nav_crit_beats_warn);
  RUN_TEST(test_nav_tap_releases_alert_until_it_clears);
  RUN_TEST(test_nav_escalation_recaptures);
  RUN_TEST(test_nav_ignores_alert_for_unknown_screen);
  RUN_TEST(test_nav_without_auto_cycle_stays);
  RUN_TEST(test_feed_claude);
  RUN_TEST(test_feed_disk_sub); RUN_TEST(test_feed_dns);
  RUN_TEST(test_nav_manual_ignores_alerts);
  RUN_TEST(test_notice_quiet_at_start);
  RUN_TEST(test_notice_finished_for_60s);
  RUN_TEST(test_notice_finished_clears_when_work_resumes);
  RUN_TEST(test_notice_waiting_until_answered);
  RUN_TEST(test_notice_dismiss);
  RUN_TEST(test_notice_one_of_two_finishes);
  return UNITY_END();
}
