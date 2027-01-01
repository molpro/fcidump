#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <type_traits>
#include <vector>
#include <cstdio>
#include <fstream>
#include <sstream>

#include "molpro/FCIdump.h"

static double testvalue(int i, int j, int k, int l) {
  auto ij = std::max(i, j) * (std::max(i, j) + 1) / 2 + std::min(i, j);
  auto kl = std::max(k, l) * (std::max(k, l) + 1) / 2 + std::min(k, l);
  return (ij + kl) * 1000 + std::abs(ij - kl) + 1;
}

TEST(testFCIdump, basic) {
  using ::testing::Pointwise;
  using ::testing::Eq;
  using ::testing::DoubleNear;
  std::string dumpname("testFCIdump.fcidump");
  std::vector<int> symmetries{1, 1, 2, 1, 2};
  std::vector<std::vector<int> > integrals;
  integrals.push_back({1, 1, 3, 3});
  integrals.push_back({2, 1, 5, 3});
  integrals.push_back({3, 1, 5, 1});
  integrals.push_back({1, 3, 5, 1});
  integrals.push_back({1, 3, 1, 5});
  integrals.push_back({1, 1, 0, 0});
  {
    remove(dumpname.c_str());
    molpro::FCIdump dump(dumpname);
    dump.addParameter("NORB", int(symmetries.size()));
    dump.addParameter("NELEC", 2);
    dump.addParameter("ISYM", 1);
    dump.addParameter("ORBSYM", symmetries);
    dump.write();
    for (const auto& labels : integrals)
      dump.writeIntegral(labels[0],
                         labels[1],
                         labels[2],
                         labels[3],
                         testvalue(labels[0], labels[1], labels[2], labels[3]));
  }

  {
    molpro::FCIdump dump(dumpname, true);
    dump.rewind();
    for (auto sym = 0; sym < 8; sym++) {
      size_t off = 0;
      for (auto i = 1; i < symmetries.size() + 1; i++)
        if (dump.orbital_symmetry(i) == sym)
          ASSERT_EQ(dump.orbital_offset(i), off++);
    }
  }

  {
    molpro::FCIdump dump(dumpname, true);
    ASSERT_THAT(dump.parameter("ORBSYM"), Pointwise(Eq(), symmetries));
    {
      double value;
      int i, j, k, l;
      dump.rewind();
      for (const auto& labels : integrals) {
        auto type = dump.nextIntegral(i, j, k, l, value);
        ASSERT_NE(type, molpro::FCIdump::endOfFile);
        ASSERT_THAT(value, DoubleNear(testvalue(labels[0], labels[1], labels[2], labels[3]), 1e-12));
        ASSERT_THAT(std::vector<int>({i, j, k, l}), Pointwise(Eq(), labels));
      }
      auto type = dump.nextIntegral(i, j, k, l, value);
      ASSERT_EQ(type, molpro::FCIdump::endOfFile);
    }

    {
      double value;
      off_t is, js, ks, ls, io, jo, ko, lo;
      unsigned int isu, jsu, ksu, lsu;
      size_t ios, jos, kos, los;
      dump.rewind();
      for (const auto& labels : integrals) {
        auto type = dump.nextIntegral(isu, ios, jsu, jos, ksu, kos, lsu, los, value);
        is=isu; js=jsu; ks=ksu; ls=lsu;
        io=ios; jo=jos; ko=kos; lo=los;
        ASSERT_NE(type, molpro::FCIdump::endOfFile);
        ASSERT_THAT(value, DoubleNear(testvalue(labels[0], labels[1], labels[2], labels[3]), 1e-12));
        if (is < 8 && ks < 8)
          ASSERT_THAT(std::vector<off_t>({is, io, js, jo, ks, ko, ls, lo}),
                      Pointwise(Eq(), std::vector<off_t>{
                          dump.orbital_symmetry(labels[0]), dump.orbital_offset(labels[0]),
                          dump.orbital_symmetry(labels[1]), dump.orbital_offset(labels[1]),
                          dump.orbital_symmetry(labels[2]), dump.orbital_offset(labels[2]),
                          dump.orbital_symmetry(labels[3]), dump.orbital_offset(labels[3])
                      }));
        else if (is < 8)
          ASSERT_THAT(std::vector<off_t>({is, io, js, jo}),
                      Pointwise(Eq(), std::vector<off_t>{
                          dump.orbital_symmetry(labels[0]), dump.orbital_offset(labels[0]),
                          dump.orbital_symmetry(labels[1]), dump.orbital_offset(labels[1])
                      }));
      }
      auto type = dump.nextIntegral(isu, ios, jsu, jos, ksu, kos, lsu, los, value);
      ASSERT_EQ(type, molpro::FCIdump::endOfFile);
    }
  }
}

TEST(testFCIdump, pureWrite) {
  using ::testing::Pointwise;
  using ::testing::Eq;
  using ::testing::DoubleNear;
  std::string dumpname("testFCIdumpPureWrite.fcidump");
  std::vector<int> symmetries{1, 1, 2, 1, 2};
  std::vector<std::vector<int> > integrals;
  integrals.push_back({1, 1, 3, 3});
  integrals.push_back({2, 1, 5, 3});
  integrals.push_back({3, 1, 5, 1});
  integrals.push_back({1, 3, 5, 1});
  integrals.push_back({1, 3, 1, 5});
  integrals.push_back({1, 1, 0, 0});
  {
    remove(dumpname.c_str());
    ASSERT_FALSE(std::ifstream(dumpname.c_str()).good())
      << "precondition: the dump file must not exist before the pure write";
    // Default construction (empty file name, old = false) — the pure-write entry point.
    molpro::FCIdump dump;
    dump.addParameter("NORB", int(symmetries.size()));
    dump.addParameter("NELEC", 2);
    dump.addParameter("ISYM", 1);
    dump.addParameter("ORBSYM", symmetries);
    ASSERT_TRUE(dump.write(dumpname));
    for (const auto& labels : integrals)
      dump.writeIntegral(labels[0],
                         labels[1],
                         labels[2],
                         labels[3],
                         testvalue(labels[0], labels[1], labels[2], labels[3]));
  }
  {
    molpro::FCIdump dump(dumpname, true);
    ASSERT_THAT(dump.parameter("ORBSYM"), Pointwise(Eq(), symmetries));
    ASSERT_THAT(dump.parameter("NELEC"), Pointwise(Eq(), std::vector<int>{2}));
    {
      double value;
      int i, j, k, l;
      dump.rewind();
      for (const auto& labels : integrals) {
        auto type = dump.nextIntegral(i, j, k, l, value);
        ASSERT_NE(type, molpro::FCIdump::endOfFile);
        ASSERT_THAT(value, DoubleNear(testvalue(labels[0], labels[1], labels[2], labels[3]), 1e-12));
        ASSERT_THAT(std::vector<int>({i, j, k, l}), Pointwise(Eq(), labels));
      }
      auto type = dump.nextIntegral(i, j, k, l, value);
      ASSERT_EQ(type, molpro::FCIdump::endOfFile);
    }
  }
  remove(dumpname.c_str());
}

static int countIntegrals(const molpro::FCIdump& dump) {
  int i, j, k, l, n = 0;
  double value;
  dump.rewind();
  while (dump.nextIntegral(i, j, k, l, value) != molpro::FCIdump::endOfFile)
    ++n;
  return n;
}

static std::string contents(const std::string& filename) {
  std::ifstream s(filename.c_str());
  std::stringstream result;
  result << s.rdbuf();
  return result.str();
}

static void makeDump(const std::string& filename) {
  molpro::FCIdump dump;
  dump.addParameter("NORB", 2);
  dump.addParameter("ORBSYM", std::vector<int>{1, 1});
  dump.write(filename);
  dump.writeIntegral(1, 1, 1, 1, 0.5);
  dump.writeIntegral(0, 0, 0, 0, 1.0);
}

TEST(testFCIdumpWrite, overwriteKeepsIntegrals) {
  std::string name("testFCIdump_overwrite.fcidump");
  makeDump(name);
  for (const auto& target : {std::string(), name, "./" + name}) {
    {
      molpro::FCIdump dump(name, true);
      ASSERT_TRUE(dump.write(target));
    }
    ASSERT_EQ(countIntegrals(molpro::FCIdump(name, true)), 2) << "target: " << target;
  }
  std::remove(name.c_str());
}

TEST(testFCIdumpWrite, appendAfterOverwrite) {
  std::string name("testFCIdump_append.fcidump");
  makeDump(name);
  {
    molpro::FCIdump dump(name, true);
    ASSERT_TRUE(dump.write());
    dump.writeIntegral(2, 2, 0, 0, 2.0);
  }
  ASSERT_EQ(countIntegrals(molpro::FCIdump(name, true)), 3);
  std::remove(name.c_str());
}

TEST(testFCIdumpWrite, missingOrbsym) {
  std::string name("testFCIdump_noorbsym.fcidump");
  molpro::FCIdump dump;
  dump.addParameter("NORB", 3);
  ASSERT_TRUE(dump.write(name));
  for (int orbital = 1; orbital <= 3; ++orbital) {
    EXPECT_EQ(dump.orbital_symmetry(orbital), 0);
    EXPECT_EQ(dump.orbital_offset(orbital), orbital - 1);
  }
  std::remove(name.c_str());
}

TEST(testFCIdumpWrite, orbsymLast) {
  std::string name("testFCIdump_orbsymlast.fcidump");
  std::ofstream(name.c_str()) << "&FCI NORB=2,\n ORBSYM=1,2,\n &END\n 1.0 0 0 0 0\n";
  molpro::FCIdump dump(name, true);
  EXPECT_EQ(dump.parameter("ORBSYM"), (std::vector<int>{1, 2}));
  EXPECT_EQ(countIntegrals(dump), 1);
  std::remove(name.c_str());
}

TEST(testFCIdumpWrite, invalidOrbsymLeavesFileAlone) {
  std::string name("testFCIdump_badorbsym.fcidump");
  makeDump(name);
  const auto before = contents(name);
  molpro::FCIdump dump(name, true);
  dump.addParameter("ORBSYM", std::vector<int>{1, 9});
  EXPECT_THROW(dump.write(), std::runtime_error);
  EXPECT_EQ(contents(name), before);
  std::remove(name.c_str());
}

TEST(testFCIdumpWrite, writeTwice) {
  std::string first("testFCIdump_first.fcidump"), second("testFCIdump_second.fcidump");
  molpro::FCIdump dump;
  dump.addParameter("ORBSYM", std::vector<int>{1});
  ASSERT_TRUE(dump.write(first));
  ASSERT_TRUE(dump.write(second));
  EXPECT_EQ(contents(first), contents(second));
  std::remove(first.c_str());
  std::remove(second.c_str());
}

TEST(testFCIdumpWrite, replaceParameter) {
  molpro::FCIdump dump;
  dump.addParameter("NELEC", 2);
  dump.addParameter("ORBSYM", std::vector<int>{1, 1});
  dump.addParameter("NORB", 2);
  dump.addParameter("NELEC", 4);
  dump.addParameter("ORBSYM", std::vector<int>{1, 2});
  EXPECT_EQ(dump.data(), ",ORBSYM=1,2,NELEC=4,NORB=2,");
}

TEST(testFCIdumpWrite, realParameterPrecision) {
  std::string name("testFCIdump_precision.fcidump");
  const std::vector<double> values{1.23456789012345678, -1.0 / 3.0};
  {
    molpro::FCIdump dump;
    dump.addParameter("ORBSYM", std::vector<int>{1});
    dump.addParameter("ECORE", values);
    ASSERT_TRUE(dump.write(name));
  }
  EXPECT_EQ(molpro::FCIdump(name, true).parameter("ECORE", std::vector<double>{}), values);
  std::remove(name.c_str());
}

TEST(testFCIdumpWrite, rewindBeforeEnd) {
  std::string name("testFCIdump_rewind.fcidump");
  makeDump(name);
  molpro::FCIdump dump(name, true);
  int i, j, k, l;
  double value;
  dump.rewind();
  dump.nextIntegral(i, j, k, l, value);
  EXPECT_EQ(countIntegrals(dump), 2);
  std::remove(name.c_str());
}

TEST(testFCIdumpRead, cStringParameter) {
  FCIdumpInitialise("");
  FCIdumpAddParameterS("TITLE", "water");
  char value[16] = "default";
  FCIdumpParameterS("TITLE", value, sizeof(value));
  EXPECT_STREQ(value, "water");
  char missing[16] = "default";
  FCIdumpParameterS("ABSENT", missing, sizeof(missing));
  EXPECT_STREQ(missing, "default");
  char truncated[4] = "abc";
  FCIdumpParameterS("TITLE", truncated, sizeof(truncated));
  EXPECT_STREQ(truncated, "wat");
}

TEST(testFCIdumpRead, nextIntegralWithoutRewind) {
  std::string name("testFCIdump_norewind.fcidump");
  makeDump(name);
  molpro::FCIdump dump(name, true);
  int i, j, k, l;
  double value = 0;
  EXPECT_EQ(dump.nextIntegral(i, j, k, l, value), molpro::FCIdump::I2aa);
  EXPECT_EQ(value, 0.5);
  std::remove(name.c_str());
}

TEST(testFCIdumpRead, orbitalsWithoutRewind) {
  std::string name("testFCIdump_orbitals.fcidump");
  makeDump(name);
  EXPECT_EQ(molpro::FCIdump(name, true).orbital_symmetry(2), 0);
  EXPECT_EQ(molpro::FCIdump(name, true).orbital_offset(2), 1);
  EXPECT_EQ(molpro::FCIdump(name, true).orbital_number(0, 1), 2);
  std::remove(name.c_str());
}

TEST(testFCIdumpRead, lowercaseHeader) {
  std::string name("testFCIdump_lowercase.fcidump");
  std::ofstream(name.c_str()) << "&fci norb=2, orbsym=1,2, title=Water,\n &end\n 1.0 1 1 0 0\n";
  molpro::FCIdump dump(name, true);
  EXPECT_EQ(dump.parameter("NORB"), std::vector<int>{2});
  EXPECT_EQ(dump.parameter("ORBSYM"), (std::vector<int>{1, 2}));
  EXPECT_EQ(dump.parameter("TITLE", std::vector<std::string>{}), std::vector<std::string>{"Water"});
  EXPECT_EQ(countIntegrals(dump), 1);
  dump.addParameter("NORB", 3);
  EXPECT_EQ(dump.data().find("norb"), std::string::npos);
  EXPECT_EQ(dump.parameter("norb"), std::vector<int>{3});
  std::remove(name.c_str());
}

TEST(testFCIdumpRead, quotedStrings) {
  std::string name("testFCIdump_quoted.fcidump");
  std::ofstream(name.c_str()) << "&FCI NORB=1, TITLE = 'a / b, c=d &END', NAMES='x y','it''s',\n"
                                 " OTHER=\"double quoted\", NELEC=2,\n &END\n 1.0 1 1 0 0\n";
  molpro::FCIdump dump(name, true);
  const std::vector<std::string> none;
  EXPECT_EQ(dump.parameter("TITLE", none), std::vector<std::string>{"a / b, c=d &END"});
  EXPECT_EQ(dump.parameter("NAMES", none), (std::vector<std::string>{"x y", "it's"}));
  EXPECT_EQ(dump.parameter("OTHER", none), std::vector<std::string>{"double quoted"});
  EXPECT_EQ(dump.parameter("NELEC"), std::vector<int>{2});
  EXPECT_EQ(countIntegrals(dump), 1);
  std::remove(name.c_str());
}

TEST(testFCIdumpRead, apostropheInUnquotedValue) {
  std::string name("testFCIdump_apostrophe.fcidump");
  std::ofstream(name.c_str()) << "&FCI TITLE=Peter's, SIZE=5'', NORB=1,\n &END\n 1.0 1 1 0 0\n";
  molpro::FCIdump dump(name, true);
  EXPECT_EQ(dump.parameter("TITLE", std::vector<std::string>{}), std::vector<std::string>{"Peter's"});
  EXPECT_EQ(countIntegrals(dump), 1);
  std::remove(name.c_str());
}

TEST(testFCIdumpRead, unterminatedString) {
  std::string name("testFCIdump_unterminated.fcidump");
  std::ofstream(name.c_str()) << "&FCI TITLE='oops, NORB=1,\n &END\n 1.0 1 1 0 0\n";
  EXPECT_THROW(molpro::FCIdump(name, true), std::runtime_error);
  std::remove(name.c_str());
}

TEST(testFCIdumpWrite, stringRoundTrip) {
  std::string name("testFCIdump_strings.fcidump");
  const std::vector<std::string> values{"water molecule", "it's", "a,b=c / &END", ""};
  {
    molpro::FCIdump dump;
    dump.addParameter("ORBSYM", 1);
    dump.addParameter("TITLE", values);
    dump.addParameter("TITLE", values); // replacement must not be confused by the contents
    dump.addParameter("NELEC", 2);
    ASSERT_TRUE(dump.write(name));
  }
  EXPECT_NE(contents(name).find("'water molecule','it''s','a,b=c / &END',''"), std::string::npos);
  molpro::FCIdump dump(name, true);
  EXPECT_EQ(dump.parameter("TITLE", std::vector<std::string>{}), values);
  EXPECT_EQ(dump.parameter("NELEC"), std::vector<int>{2});
  std::remove(name.c_str());
}

TEST(testFCIdumpWrite, integralPrecision) {
  std::string name("testFCIdump_exact.fcidump");
  const std::vector<double> values{0.1 + 0.2, -1.0 / 3.0, 2.0 / 7.0 * 1e-9};
  {
    molpro::FCIdump dump;
    dump.addParameter("ORBSYM", 1);
    ASSERT_TRUE(dump.write(name));
    for (const auto& v : values)
      dump.writeIntegral(1, 1, 0, 0, v);
  }
  molpro::FCIdump dump(name, true);
  int i, j, k, l;
  double value;
  dump.rewind();
  for (const auto& v : values) {
    dump.nextIntegral(i, j, k, l, value);
    EXPECT_EQ(value, v);
  }
  std::remove(name.c_str());
}

TEST(testFCIdumpC, roundTrip) {
  const char* name = "testFCIdump_c.fcidump";
  const int orbsym[] = {1, 2};
  const double ecore[] = {1.5};
  FCIdumpInitialise("");
  FCIdumpAddParameterI("ORBSYM", orbsym, 2);
  FCIdumpAddParameterF("ECORE", ecore, 1);
  FCIdumpAddParameterS("TITLE", "two words");
  ASSERT_EQ(FCIdumpWrite(name, 0), 1);
  FCIdumpWriteIntegral(2, 1, 0, 0, 0.25);

  FCIdumpInitialise(name);
  int symmetries[] = {0, 0};
  FCIdumpParameterI("ORBSYM", symmetries, 2);
  EXPECT_EQ(symmetries[0], 1);
  EXPECT_EQ(symmetries[1], 2);
  double real[] = {0};
  FCIdumpParameterF("ECORE", real, 1);
  EXPECT_EQ(real[0], 1.5);
  char title[32] = "";
  FCIdumpParameterS("TITLE", title, sizeof(title));
  EXPECT_STREQ(title, "two words");
  int i, j, k, l;
  double value;
  FCIdumpRewind();
  FCIdumpNextIntegral(&i, &j, &k, &l, &value);
  EXPECT_EQ(std::vector<int>({i, j, k, l}), std::vector<int>({2, 1, 0, 0}));
  EXPECT_EQ(value, 0.25);
  EXPECT_EQ(FCIdumpNextIntegral(&i, &j, &k, &l, &value), molpro::FCIdump::endOfFile);
  std::remove(name);
}
