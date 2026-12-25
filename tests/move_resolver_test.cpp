#include "animation/spritesheet.hpp"
#include "combat/fighter.hpp"
#include "combat/moveresolver.hpp"
#include "input/keyboardcontroller.hpp"

#include <gtest/gtest.h>
#include <memory>

namespace {

class FightTest : public testing::Test
{
protected:
  SpriteSheet sheet{ "assets/pikachu.json" };
  std::shared_ptr<FighterDefinition> catalog;
  KeyboardController keyboard{ { { Control::One, SDL_SCANCODE_J },
                                 { Control::Two, SDL_SCANCODE_K },
                                 { Control::Left, SDL_SCANCODE_A },
                                 { Control::Right, SDL_SCANCODE_D } } };
  std::unique_ptr<Fighter> player;
  Tick tick = 0;

  void SetUp() override
  {
    sheet.load(nullptr);
    catalog = std::make_shared<FighterDefinition>(
      sheet, "data/commands.json", "data/moves.json");
    player = std::make_unique<Fighter>(Vec2{ 0, 0 }, Facing::Right, catalog);
  }

  static SDL_Event key(SDL_Scancode code, bool down = true)
  {
    SDL_Event event{};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = code;
    event.key.down = down;
    return event;
  }

  void frame(const std::vector<SDL_Event>& events = {}, bool face_right = true)
  {
    keyboard.ingest(events, tick);
    player->advance_move_time();
    player->update_facing(face_right);
    player->update(keyboard.get_commands(), tick++);
  }

  void idle_until(Tick next_tick)
  {
    while (tick < next_tick) {
      frame();
    }
  }
};

TEST_F(FightTest, JabStartsImmediatelyAndReturnsToNeutralWithoutNewInput)
{
  frame({ key(SDL_SCANCODE_J) });
  EXPECT_EQ(player->action().move->name, "jab");
  EXPECT_EQ(player->action().elapsed, 0u);
  idle_until(28);
  EXPECT_EQ(player->action().move->name, "jab");
  frame();
  EXPECT_EQ(player->action().move->name, "neutral");
  idle_until(100);
  EXPECT_EQ(player->action().move->name, "neutral");
}

TEST_F(FightTest, EarlyFollowUpExecutesOnFirstCancelTickEvenAfterRelease)
{
  frame({ key(SDL_SCANCODE_J) });
  frame({ key(SDL_SCANCODE_J, false), key(SDL_SCANCODE_K) });
  frame({ key(SDL_SCANCODE_K, false) });
  idle_until(19);
  EXPECT_EQ(player->action().move->name, "jab");
  frame();
  EXPECT_EQ(player->action().move->name, "finisher");
  EXPECT_EQ(player->action().elapsed, 0u);
  idle_until(52);
  EXPECT_EQ(player->action().move->name, "neutral");
}

TEST_F(FightTest, LastLegalCancelWinsOverStandaloneTwo)
{
  frame({ key(SDL_SCANCODE_J) });
  frame({ key(SDL_SCANCODE_J, false) });
  idle_until(23);
  frame({ key(SDL_SCANCODE_K) });
  EXPECT_EQ(player->action().move->name, "finisher");
}

TEST_F(FightTest, LateFollowUpCannotLeakThroughRecovery)
{
  frame({ key(SDL_SCANCODE_J) });
  frame({ key(SDL_SCANCODE_J, false) });
  idle_until(24);
  frame({ key(SDL_SCANCODE_K) });
  EXPECT_EQ(player->action().move->name, "jab");
  idle_until(29);
  EXPECT_EQ(player->action().move->name, "neutral");
  frame({ key(SDL_SCANCODE_K, false) });
  frame({ key(SDL_SCANCODE_K) });
  EXPECT_EQ(player->action().move->name, "straight");
}

TEST_F(FightTest, UncancellableMoveIgnoresFurtherCommands)
{
  frame({ key(SDL_SCANCODE_K) });
  frame({ key(SDL_SCANCODE_K, false), key(SDL_SCANCODE_J) });
  frame({ key(SDL_SCANCODE_J, false), key(SDL_SCANCODE_K) });
  EXPECT_EQ(player->action().move->name, "straight");
  idle_until(31);
  EXPECT_EQ(player->action().move->name, "neutral");
}

TEST_F(FightTest, PunchHoldsFacingUntilRecoveryAndWalkCanTurn)
{
  frame({ key(SDL_SCANCODE_D) });
  EXPECT_EQ(player->action().move->name, "walk");
  frame({}, false);
  EXPECT_EQ(player->get_facing(), Facing::Left);
  frame({ key(SDL_SCANCODE_J) }, false);
  const int start_x = player->get_anchor().x;
  idle_until(30);
  EXPECT_EQ(player->get_facing(), Facing::Left);
  EXPECT_EQ(player->get_anchor().x, start_x);
  frame();
  EXPECT_EQ(player->get_facing(), Facing::Right);
  EXPECT_EQ(player->action().move->name, "walk");
  EXPECT_EQ(player->get_anchor().x, start_x + 1);
}

TEST_F(FightTest, AnimationUsesExportedDurationsAndHoldsLastPose)
{
  const auto& clip = *sheet.get_animation("punch");
  frame({ key(SDL_SCANCODE_J) });
  idle_until(6);
  EXPECT_EQ(&player->frame(), &clip.frame(0));
  frame();
  EXPECT_EQ(&player->frame(), &clip.frame(1));
  idle_until(28);
  EXPECT_EQ(&player->frame(), &clip.frame(3));
}

TEST_F(FightTest, ResolverUsesBindingPriorityRegardlessOfCandidateOrder)
{
  const auto one = catalog->commands.command_id("one");
  const auto two = catalog->commands.command_id("two");
  const CommandEvent matches[] = { { two, 10, 10 }, { one, 10, 10 } };
  MoveState current{ &catalog->moves[catalog->neutral] };
  const auto request = MoveResolver::resolve(*catalog, current, matches);
  ASSERT_TRUE(request);
  EXPECT_EQ(request->target, catalog->move_id("jab"));
}

TEST_F(FightTest, ReenteringSameMoveCannotInheritPendingCancel)
{
  const auto* jab = &catalog->moves[catalog->move_id("jab")];
  MoveState current{ jab, 5 };
  const CommandEvent matches[] = {
    { catalog->commands.command_id("one_two"), 105, 100 }
  };
  EXPECT_FALSE(MoveResolver::resolve(*catalog, current, matches));
  ASSERT_TRUE(current.pending);
  current = MoveState{ jab, 19 };
  EXPECT_FALSE(MoveResolver::resolve(*catalog, current, {}));
}

class StringTest : public FightTest
{
protected:
  void SetUp() override
  {
    sheet.load(nullptr);
    catalog = std::make_shared<FighterDefinition>(
      sheet, "tests/string_commands.json", "tests/string_moves.json");
    player = std::make_unique<Fighter>(Vec2{ 0, 0 }, Facing::Right, catalog);
  }
};

TEST_F(StringTest, BufferedSecondAttackPreservesThirdAttackPrefix)
{
  frame({ key(SDL_SCANCODE_J) });
  frame({ key(SDL_SCANCODE_J, false), key(SDL_SCANCODE_K) });
  frame({ key(SDL_SCANCODE_K, false) });
  idle_until(5);
  EXPECT_EQ(player->action().move->name, "first");
  frame();
  EXPECT_EQ(player->action().move->name, "second");
  frame({ key(SDL_SCANCODE_J) });
  EXPECT_EQ(player->action().move->name, "third");
}

TEST_F(StringTest, ClosingOneCancelRoutePreservesAnother)
{
  frame({ key(SDL_SCANCODE_J) });
  frame({ key(SDL_SCANCODE_J, false) });
  idle_until(6);
  frame({ key(SDL_SCANCODE_A) });
  EXPECT_EQ(player->action().move->name, "third");
}

TEST_F(StringTest, ExpiredRouteCannotBorrowAnotherRoutesDeadline)
{
  frame({ key(SDL_SCANCODE_J) });
  frame({ key(SDL_SCANCODE_J, false) });
  idle_until(4);
  frame({ key(SDL_SCANCODE_K) });
  idle_until(8);
  EXPECT_EQ(player->action().move->name, "first");
}

} // namespace
