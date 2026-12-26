#include "skill.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace ttserver {
namespace {

constexpr double kBeta = 25.0 / 6.0;            // how much one result says about the skill
constexpr double kDrift = 25.0 / 300.0;         // skill changes with time
constexpr double kDrawProbability = 0.02;
constexpr double kSmallestDeviation = 0.5;

double Density(double x) { return std::exp(-0.5 * x * x) / std::sqrt(2.0 * std::numbers::pi); }
double Cumulative(double x) { return 0.5 * std::erfc(-x / std::numbers::sqrt2); }

struct Step {
  double mean;        // how far the mean moves, in standard deviations
  double variance;    // which part of the variance goes away
};

Step StepOfWin(double difference, double margin) {
  const double x = difference - margin;
  const double chance = Cumulative(x);
  const double mean = chance > 1e-12 ? Density(x) / chance : -x;
  return {mean, std::clamp(mean * (mean + x), 0.0, 1.0)};
}

Step StepOfDraw(double difference, double margin) {
  const double size = std::abs(difference);
  const double chance = Cumulative(margin - size) - Cumulative(-margin - size);
  if (chance < 1e-12) return {difference < 0.0 ? 1.0 : -1.0, 1.0};
  const double low = Density(-margin - size), high = Density(margin - size);
  const double mean = (low - high) / chance;
  const double variance = mean * mean + ((margin - size) * high + (margin + size) * low) / chance;
  return {difference < 0.0 ? -mean : mean, std::clamp(variance, 0.0, 1.0)};
}

// The number that a normal variable is below with this probability.
double Quantile(double probability) {
  double low = -8.0, high = 8.0;
  for (int i = 0; i < 60; ++i) {
    const double middle = 0.5 * (low + high);
    (Cumulative(middle) < probability ? low : high) = middle;
  }
  return 0.5 * (low + high);
}

}  // namespace

int SkillRating::Level() const {
  return std::clamp(static_cast<int>(std::floor(Conservative())) + 1, 1, 50);
}

// Each player is compared with every opponent, and all these steps are made at once with equal parts.
void UpdateSkill(const std::vector<SkillResult>& results) {
  struct Change {
    double mean = 0.0;
    double variance = 1.0;
    int opponents = 0;
  };
  static const double kDrawMargin =
      Quantile(0.5 * (kDrawProbability + 1.0)) * std::numbers::sqrt2 * kBeta;

  std::vector<Change> changes(results.size());
  std::vector<double> variances(results.size());
  for (std::size_t i = 0; i < results.size(); ++i) {
    const double deviation = results[i].rating->deviation;
    variances[i] = deviation * deviation + kDrift * kDrift;
  }
  for (std::size_t i = 0; i < results.size(); ++i) {
    for (std::size_t k = 0; k < results.size(); ++k) {
      if (i != k && results[i].team != results[k].team) ++changes[i].opponents;
    }
    for (std::size_t k = 0; k < results.size(); ++k) {
      if (i == k || results[i].team == results[k].team) continue;
      const double part = 1.0 / changes[i].opponents;
      const double spread = std::sqrt(2.0 * kBeta * kBeta + variances[i] + variances[k]);
      const double difference = (results[i].rating->mean - results[k].rating->mean) / spread;
      const double margin = kDrawMargin / spread;
      double direction = 1.0;
      Step step{};
      if (results[i].score > results[k].score) {
        step = StepOfWin(difference, margin);
      } else if (results[i].score < results[k].score) {
        step = StepOfWin(-difference, margin);
        direction = -1.0;
      } else {
        step = StepOfDraw(difference, margin);
      }
      changes[i].mean += part * direction * variances[i] / spread * step.mean;
      changes[i].variance -= part * variances[i] / (spread * spread) * step.variance;
    }
  }
  for (std::size_t i = 0; i < results.size(); ++i) {
    if (changes[i].opponents == 0) continue;
    SkillRating& rating = *results[i].rating;
    rating.mean += changes[i].mean;
    rating.deviation = std::max(
        kSmallestDeviation, std::sqrt(variances[i] * std::max(changes[i].variance, 0.0001)));
    ++rating.games;
  }
}

}  // namespace ttserver
