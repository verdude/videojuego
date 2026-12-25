#include "animation/spritesheet.hpp"
#include "combat/fightsimulation.hpp"

#include <gtest/gtest.h>
#include <memory>

namespace {

constexpr auto press = InputChange::pressed;
constexpr auto release = InputChange::released;
const Input jab[] = { { Control::One, press, 0 } };
const Input straight[] = { { Control::Two, press, 0 } };
const Input follow[] = { { Control::One, release, 1 },
                         { Control::Two, press, 1 } };
const Input right[] = { { Control::Right, press, 0 } };
const Input left[] = { { Control::Left, press, 0 } };

void
advance_to(FightSimulation& fight, Tick next)
{
  while (fight.next_tick() < next && !fight.over()) {
    fight.step();
  }
}

class CollisionTest : public testing::Test
{
protected:
  SpriteSheet sheet{ "assets/pikachu.json" };
  std::shared_ptr<FighterDefinition> catalog;

  void SetUp() override
  {
    sheet.load(nullptr);
    catalog = std::make_shared<FighterDefinition>(
      sheet, "data/commands.json", "data/moves.json");
  }

  FightSimulation fight(int a, int b, unsigned hp = 100)
  {
    return FightSimulation(Fighter({ a, 100 }, Facing::Right, catalog, hp),
                           Fighter({ b, 100 }, Facing::Left, catalog, hp),
                           266);
  }

  // Isolate geometry cases without changing the artist's sheet.
  void single_pose(const char* tag, AnimationFrame frame)
  {
    auto& clip = *sheet.get_animation(tag);
    clip = AnimationClip(tag);
    clip.insert(std::move(frame));
  }

  void use_fallback(const char* tag)
  {
    auto frame = sheet.get_animation(tag)->frame(0);
    frame.pushboxes.clear();
    single_pose(tag, frame);
  }
};

TEST_F(CollisionTest, PivotAndMirroringUseCanvasBoundsAndRequirePositiveOverlap)
{
  auto sim = fight(50, 98);
  const auto& punch = sheet.get_animation("punch")->frame(3);
  ASSERT_EQ(punch.hitboxes.size(), 1u);
  const auto& fist = punch.hitboxes[0];
  EXPECT_EQ(sim.fighter(0).world_box(fist).x, 70 * subpixels);
  EXPECT_EQ(sim.fighter(1).world_box(fist).x, 70 * subpixels);
  EXPECT_EQ(sim.fighter(1).world_box(fist).y, 84 * subpixels);
  sim.step(jab);
  advance_to(sim, 24);
  EXPECT_EQ(sim.fighter(1).health(), 100u);
  EXPECT_FALSE(sim.fighter(0).hitboxes().empty());
  sim.step();
  EXPECT_TRUE(sim.fighter(0).hitboxes().empty());
  EXPECT_FALSE(sim.fighter(0).frame().hitboxes.empty());
}

TEST_F(CollisionTest, HitOnceThenHoldStunAndResumeHeldWalkOnFirstFreeTick)
{
  auto sim = fight(50, 80);
  sim.step(jab);
  advance_to(sim, 18);
  EXPECT_EQ(sim.fighter(1).health(), 100u);
  EXPECT_TRUE(sim.step().hit[1]);
  const auto& victim = sim.fighter(1);
  EXPECT_EQ(victim.health(), 99u);
  EXPECT_TRUE(sim.fighter(0).hitboxes().empty());
  EXPECT_FALSE(sim.fighter(0).active_boxes().empty());
  EXPECT_EQ(victim.get_anchor().x, 80);
  EXPECT_EQ(victim.stun_remaining(), 20u);
  EXPECT_EQ(&victim.frame(), &sheet.get_animation("hitstun")->frame(0));
  const Input during[] = { { Control::Right, press, 19 },
                           { Control::One, press, 19 } };
  sim.step({}, during);
  EXPECT_EQ(victim.get_anchor().x, 82);
  advance_to(sim, 25);
  EXPECT_EQ(&victim.frame(), &sheet.get_animation("hitstun")->frame(1));
  EXPECT_EQ(victim.health(), 99u);
  EXPECT_EQ(victim.get_anchor().x, 88);
  advance_to(sim, 39);
  EXPECT_EQ(victim.action().move->name, "hitstun");
  sim.step();
  EXPECT_EQ(victim.action().move->name, "walk");
  EXPECT_EQ(victim.get_anchor().x, 89);
}

TEST_F(CollisionTest, UnequalTradeAppliesBothIncomingEffectsRegardlessOfSlot)
{
  for (const bool swap : { false, true }) {
    auto sim = swap ? fight(90, 50) : fight(50, 90);
    if (swap) {
      sim.step(straight, jab);
    } else {
      sim.step(jab, straight);
    }
    advance_to(sim, 18);
    const auto result = sim.step();
    EXPECT_TRUE(result.hit[0] && result.hit[1]);
    const auto& light = sim.fighter(swap ? 1 : 0);
    const auto& heavy = sim.fighter(swap ? 0 : 1);
    EXPECT_EQ(light.health(), 98u);
    EXPECT_EQ(heavy.health(), 99u);
    EXPECT_EQ(light.stun_remaining(), 16u);
    EXPECT_EQ(heavy.stun_remaining(), 20u);
    advance_to(sim, 25);
    EXPECT_EQ(light.get_anchor().x, 34);
    EXPECT_EQ(heavy.get_anchor().x, 90);
  }
}

TEST_F(CollisionTest, DisjointFistsTradeOnceEvenWhenNoHurtboxIsReached)
{
  auto pose = sheet.get_animation("punch")->frame(3);
  pose.hurtboxes.clear();
  pose.hitboxes.push_back(pose.hitboxes.front());
  single_pose("punch", pose);
  auto sim = fight(50, 100);
  const auto events = sim.step(jab, jab);
  EXPECT_TRUE(events.hit[0] && events.hit[1]);
  EXPECT_EQ(sim.fighter(0).health(), 99u);
  EXPECT_EQ(sim.fighter(1).health(), 99u);
}

TEST_F(CollisionTest, FistsAndBodiesTogetherCanDoubleKoWithoutDoubleDamage)
{
  auto sim = fight(50, 100, 1);
  sim.step(jab, jab);
  advance_to(sim, 19);
  ASSERT_TRUE(sim.over());
  EXPECT_EQ(sim.fighter(0).health(), 0u);
  EXPECT_EQ(sim.fighter(1).health(), 0u);
  sim.step();
  EXPECT_EQ(sim.next_tick(), 19u);
}

TEST_F(CollisionTest, InterruptionDropsAPendingFinisher)
{
  auto sim = fight(50, 78);
  sim.step(jab, jab);
  sim.step(follow);
  ASSERT_TRUE(sim.fighter(0).action().pending);
  advance_to(sim, 19);
  EXPECT_FALSE(sim.fighter(0).action().pending);
  EXPECT_EQ(sim.fighter(0).action().move->name, "hitstun");
  advance_to(sim, 40);
  EXPECT_EQ(sim.fighter(0).action().move->name, "neutral");
}

TEST_F(CollisionTest, BufferedFinisherWorksOnWhiffAndRestunsOnlyWithinReach)
{
  for (int distance : { 38, 39, 80 }) {
    auto sim = fight(50, 50 + distance);
    sim.step(jab);
    sim.step(follow);
    advance_to(sim, 20);
    EXPECT_EQ(sim.fighter(0).action().move->name, "finisher");
    advance_to(sim, 37);
    EXPECT_EQ(sim.fighter(0).get_anchor().x, 54);
    EXPECT_EQ(sim.step().hit[1], distance == 38);
    const auto& victim = sim.fighter(1);
    if (distance == 38) {
      EXPECT_EQ(victim.stun_remaining(), 24u);
      EXPECT_EQ(victim.health(), 96u);
    } else {
      EXPECT_EQ(victim.health(), distance == 39 ? 99u : 100u);
    }
  }
}

TEST_F(CollisionTest, OneWalkerPushesAtExactlyOneThirdUntilTheWall)
{
  use_fallback("walk");
  use_fallback("neutral");
  auto sim = fight(50, 74);
  sim.step(right);
  EXPECT_EQ(sim.fighter(0).position_subpx().x, 50 * subpixels + subpixels / 3);
  advance_to(sim, 30);
  EXPECT_EQ(sim.fighter(0).get_anchor().x, 60);
  EXPECT_EQ(sim.fighter(1).get_anchor().x, 84);
  advance_to(sim, 600);
  EXPECT_EQ(sim.fighter(0).get_anchor().x, 230);
  EXPECT_EQ(sim.fighter(1).get_anchor().x, 254);

  auto mirror = fight(74, 50);
  mirror.step(left);
  advance_to(mirror, 30);
  EXPECT_EQ(mirror.fighter(0).get_anchor().x, 64);
  EXPECT_EQ(mirror.fighter(1).get_anchor().x, 40);
}

TEST_F(CollisionTest, OpposingWalkersStopAndRetreatIsFree)
{
  use_fallback("walk");
  auto sim = fight(50, 76);
  sim.step(right, left);
  advance_to(sim, 20);
  EXPECT_EQ(sim.fighter(0).get_anchor().x, 51);
  EXPECT_EQ(sim.fighter(1).get_anchor().x, 75);
  const Input retreat[] = { { Control::Left, release, 20 },
                            { Control::Right, press, 20 } };
  sim.step({}, retreat);
  EXPECT_EQ(sim.fighter(0).get_anchor().x, 52);
  EXPECT_EQ(sim.fighter(1).get_anchor().x, 76);
}

TEST_F(CollisionTest, AuthoredPushboxesReplaceFallbackAndRespectVerticalOverlap)
{
  auto pose = sheet.get_animation("neutral")->frame(0);
  pose.pushboxes = { { -4, -12, 8, 12 },
                     { 4, -8, 4, 8 },
                     { -35, -60, 26, 10 } };
  single_pose("neutral", pose);
  auto sim = fight(70, 80);
  sim.step();
  EXPECT_EQ(sim.fighter(0).get_anchor().x, 67);
  EXPECT_EQ(sim.fighter(1).get_anchor().x, 83);
}

TEST_F(CollisionTest, FastAttackCannotSwapSidesOrPushLikeWalking)
{
  use_fallback("neutral");
  use_fallback("punch");
  catalog->moves[catalog->move_id("jab")].motion = { { { 0, 1 }, 150 } };
  auto sim = fight(50, 100);
  sim.step(jab);
  EXPECT_EQ(sim.fighter(0).get_anchor().x, 76);
  EXPECT_EQ(sim.fighter(1).get_anchor().x, 100);
}

TEST_F(CollisionTest, ReplayRestoresBufferedStringAndHitReactions)
{
  auto predicted = fight(50, 80);
  predicted.step(jab);
  predicted.step(follow);
  const auto before_impact = predicted;
  auto replay = before_impact;
  for (int i = 0; i < 65; ++i) {
    EXPECT_EQ(predicted.step(), replay.step());
    for (std::size_t slot : { 0u, 1u }) {
      const auto& a = predicted.fighter(slot);
      const auto& b = replay.fighter(slot);
      EXPECT_EQ(a.health(), b.health());
      EXPECT_EQ(a.position_subpx().x, b.position_subpx().x);
      EXPECT_EQ(a.action().move, b.action().move);
      EXPECT_EQ(a.action().elapsed, b.action().elapsed);
      EXPECT_EQ(a.action().has_hit, b.action().has_hit);
      EXPECT_EQ(a.stun_remaining(), b.stun_remaining());
    }
  }
  EXPECT_EQ(predicted.fighter(1).health(), 96u);
}

TEST_F(CollisionTest, CorrectedWalkInputReplacesPredictedHitWithWhiff)
{
  auto sim = fight(50, 90);
  sim.step(jab);
  sim.step(follow);
  const auto snapshot = sim;
  advance_to(sim, 19);
  ASSERT_EQ(sim.fighter(1).health(), 99u);

  sim = snapshot;
  auto clean = fight(50, 90);
  clean.step(jab);
  clean.step(follow);
  const Input retreat[] = { { Control::Right, press, 2 } };
  sim.step({}, retreat);
  clean.step({}, retreat);
  for (int i = 0; i < 45; ++i) {
    EXPECT_EQ(sim.step(), clean.step());
    EXPECT_EQ(sim.fighter(1).health(), 100u);
    EXPECT_EQ(sim.fighter(1).position_subpx().x,
              clean.fighter(1).position_subpx().x);
    EXPECT_EQ(sim.fighter(0).action().move, clean.fighter(0).action().move);
  }
}

TEST_F(CollisionTest, WiderReactionSeparatesImmediatelyWithoutASecondStrike)
{
  auto pose = sheet.get_animation("hitstun")->frame(0);
  pose.pushboxes = { { -22, -32, 44, 32 } };
  single_pose("hitstun", pose);
  auto sim = fight(50, 80);
  sim.step(jab, jab);
  advance_to(sim, 19);
  EXPECT_EQ(sim.fighter(1).position_subpx().x -
              sim.fighter(0).position_subpx().x,
            44 * subpixels);
  EXPECT_EQ(sim.fighter(0).health(), 99u);
  EXPECT_EQ(sim.fighter(1).health(), 99u);
}

TEST_F(CollisionTest, DefenderOwnsReactionAndRequiresHitstun)
{
  auto opponent = std::make_shared<FighterDefinition>(*catalog);
  catalog->moves[catalog->move_id("jab")].on_hit->reaction = "heavy";
  auto make_fight = [&] {
    return FightSimulation(Fighter({ 50, 100 }, Facing::Right, catalog),
                           Fighter({ 80, 100 }, Facing::Left, opponent),
                           266);
  };
  EXPECT_THROW(make_fight(), std::runtime_error);
  opponent->reactions.emplace("heavy", opponent->reactions.at("standing"));
  opponent->reactions.at("heavy").animation = sheet.get_animation("walk");
  auto sim = make_fight();
  sim.step(jab);
  advance_to(sim, 19);
  EXPECT_EQ(&sim.fighter(1).frame(), &sheet.get_animation("walk")->frame(0));

  *sheet.get_animation("hitstun") = AnimationClip("hitstun");
  EXPECT_THROW(
    FighterDefinition(sheet, "data/commands.json", "data/moves.json"),
    std::runtime_error);
}

} // namespace
