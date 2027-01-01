#ifdef MOLPRO_OBSOLETE
#include "molpro_config.h"
#else
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#endif
#include "molpro/FCIdump.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <fstream>
#include <istream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <sys/stat.h>
#include <unistd.h>
#ifdef EXTERN_OSTREAM_COUT
#define XOUT EXTERN_OSTREAM_COUT
extern std::ostream& XOUT;
#else
#define XOUT std::cout
#endif

// namelist keys and terminators are case-insensitive
static std::string upper(std::string s) {
  for (auto& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return s;
}

static bool endOfNamelist(const std::string& word) { return word == "/" || upper(word) == "&END"; }

// A quote starts a character string only at the start of a value; elsewhere it is an ordinary character
static bool opensString(char c, char previous) {
  return (c == '\'' || c == '"') && (previous == '=' || previous == ',');
}

// Read the next word of a namelist, keeping white space that is inside a character string.
// previous is the last character of the preceding words, and quote is left non-zero if a string is not terminated
static bool nextWord(std::istream& s, std::string& word, char& previous, char& quote) {
  word.clear();
  char c, closed = 0; // closed: the quote that has just ended a string
  while (s.get(c)) {
    const char justClosed = closed;
    closed = 0;
    if (quote != 0) {
      if (c == quote) { // a doubled quote closes the string and immediately reopens it
        closed = c;
        quote = 0;
      }
      if (c != '\n' && c != '\r') word += c;
    } else if (std::isspace(static_cast<unsigned char>(c))) {
      if (!word.empty()) return true;
      continue;
    } else {
      if (opensString(c, previous) || c == justClosed) quote = c;
      word += c;
    }
    previous = c;
  }
  return !word.empty();
}

// A copy of the namelist with the contents of character strings blanked out, for finding delimiters
static std::string mask(std::string namelist) {
  char quote = 0, previous = 0, closed = 0;
  for (auto& c : namelist) {
    const char original = c;
    const char justClosed = closed;
    closed = 0;
    if (quote != 0) {
      if (c == quote) {
        closed = c;
        quote = 0;
      } else
        c = '_';
    } else if (opensString(c, previous) || c == justClosed)
      quote = c;
    previous = original;
  }
  return namelist;
}

static std::string quoted(const std::string& value) {
  std::string result = "'";
  for (const auto& c : value) {
    result += c;
    if (c == '\'') result += c;
  }
  return result + "'";
}

static std::string unquoted(const std::string& value) {
  if (value.size() < 2 || (value.front() != '\'' && value.front() != '"') || value.back() != value.front())
    return value;
  std::string result;
  for (size_t i = 1; i + 1 < value.size(); ++i) {
    result += value[i];
    if (value[i] == value.front() && value[i + 1] == value.front()) ++i;
  }
  return result;
}

// position of ",key=" in the namelist
static size_t findKey(const std::string& namelist, const std::string& key) {
  return upper(mask(namelist)).find(upper("," + key + "="));
}

molpro::FCIdump::FCIdump(std::string filename, bool old)
    : _fileName(std::move(filename)), namelistData(",") {
  if (_fileName.empty()) return;
  std::ifstream s;
  s.open(_fileName.c_str());
  if ((s.rdstate() & std::ifstream::failbit) != 0) {
    if (old) {
      std::cerr << "Error opening " << _fileName << std::endl;
      throw std::runtime_error("FCIDUMP::parameter file missing");
    }
  } else {
    // cache the namelist data
    std::string ss;
    s >> ss;
    namelistData = ","; // forget the first word of namelist
    char previous = ',', quote = 0;
    while (nextWord(s, ss, previous, quote) && !endOfNamelist(ss))
      namelistData.append(ss);
    if (quote != 0) throw std::runtime_error("FCIdump: unterminated character string in " + _fileName);
  }
  namelistData.append(",DUMMY_KEY=,"); // dummy entry at end to simplify parsing
//  XOUT <<"namelistData=" <<namelistData <<std::endl;
}

molpro::FCIdump::~FCIdump() {
  if (outputStream.is_open()) outputStream.close();
}

std::string molpro::FCIdump::fileName() const {
  return _fileName;
}

std::vector<int> molpro::FCIdump::parameter(const std::string& key,
                                            const std::vector<int>& def) const { // dirty sucking in from FCIDUMP namelist
  std::vector<int> answer;
  std::vector<std::string> strings = parameter(key, std::vector<std::string>(1, " "));
  if (strings == std::vector<std::string>(1, " ")) return def;
  for (std::vector<std::string>::const_iterator s1 = strings.begin(); s1 != strings.end(); s1++) {
    int i;
    std::istringstream b(*s1);
    b >> i;
    answer.push_back(i);
  }
  return answer;
}

std::vector<double> molpro::FCIdump::parameter(const std::string& key,
                                               const std::vector<double>& def) const { // dirty sucking in from FCIDUMP namelist
  std::vector<double> answer;
  std::vector<std::string> strings = parameter(key, std::vector<std::string>(1, " "));
  if (strings == std::vector<std::string>(1, " ")) return def;
  for (std::vector<std::string>::const_iterator s1 = strings.begin(); s1 != strings.end(); s1++) {
    double i;
    std::istringstream b(*s1);
    b >> i;
    answer.push_back(i);
  }
  return answer;
}

std::vector<std::string> molpro::FCIdump::parameter(const std::string& key,
                                                    const std::vector<std::string>& def) const { // dirty sucking in from FCIDUMP namelist
  std::vector<std::string> answer;
  size_t pos = findKey(namelistData, key);
  if (pos == std::string::npos) return def;
  const auto masked = mask(namelistData);
  pos = masked.find('=', pos) + 1;
  size_t pose = masked.find('=', pos);
  pose = masked.find_last_of(',', pose) + 1;
  for (size_t posNext = pos; posNext < pose; pos = posNext) {
    posNext = masked.find(',', pos) + 1;
    answer.push_back(namelistData.substr(pos, posNext - pos - 1));
  }
  // the last entry of the namelist is followed by an extra comma
  if (answer.size() > 1 && answer.back().empty()) answer.pop_back();
  for (auto& value : answer)
    value = unquoted(value);
  return answer;
}

void molpro::FCIdump::addParameter(const std::string& key, const std::vector<std::string>& values) {
  std::vector<std::string> strings;
  for (const auto& v : values)
    strings.push_back(quoted(v));
  setParameter(key, strings);
}
void molpro::FCIdump::setParameter(const std::string& key, const std::vector<std::string>& values) {
//  XOUT << "molpro::FCIdump::addParameter namelistData originally "<<namelistData<<std::endl;
  // remove any existing values
  const size_t length = key.size() + 2; // of ",key="
  size_t start;
  while ((start = findKey(namelistData, key)) != std::string::npos) {
    const auto masked = mask(namelistData);
    size_t end = masked.find('=', start + length);
    end = (end == std::string::npos) ? masked.size() : masked.rfind(',', end) + 1;
    if (end < start + length) end = start + length;
    namelistData.erase(start + 1, end - start - 1);
  }
  if (values.empty()) return;
  namelistData.erase(0, 1);
  for (auto s = values.rbegin(); s != values.rend(); s++)
    namelistData.insert(0, (*s) + ",");
  namelistData.insert(0, "," + key + "=");
//  XOUT << "molpro::FCIdump::addParameter namelistData set to "<<namelistData<<std::endl;
}
void molpro::FCIdump::addParameter(const std::string& key, const std::vector<int>& values) {
  std::vector<std::string> valuess;
  for (const auto& v: values) {
    std::ostringstream ss;
    ss << v;
    valuess.push_back(ss.str());
  }
  setParameter(key, valuess);
}
void molpro::FCIdump::addParameter(const std::string& key, const std::vector<double>& values) {
  std::vector<std::string> valuess;
  for (const auto& v : values) {
    std::ostringstream ss;
    ss << std::setprecision(17) << v;
    valuess.push_back(ss.str());
  }
  setParameter(key, valuess);
}
void molpro::FCIdump::addParameter(const std::string& key, const std::string& value) {
  addParameter(key, std::vector<std::string>(1, value));
}
void molpro::FCIdump::addParameter(const std::string& key, const int& value) {
  addParameter(key, std::vector<int>(1, value));
}
void molpro::FCIdump::addParameter(const std::string& key, const double& value) {
  addParameter(key, std::vector<double>(1, value));
}

void molpro::FCIdump::rewind() const {
  if (stream.is_open()) stream.close();
  stream.clear();
  stream.open(_fileName.c_str());
  std::string ss;
  char previous = ',', quote = 0;
  while (nextWord(stream, ss, previous, quote) && !endOfNamelist(ss));
  uhf = parameter("IUHF").at(0) != 0;
  orbital_numbers.clear();
  orbital_numbers.resize(8);
  orbital_symmetries.clear();
  orbital_offsets.clear();
  size_t count = 0;
  auto symmetries = parameter("ORBSYM", std::vector<int>());
  if (symmetries.empty()) { // no symmetry information: all orbitals in the first symmetry
    const auto norb = parameter("NORB").at(0);
    if (norb > 0) symmetries.assign(norb, 1);
  }
  for (const auto& s : symmetries) {
    if (s < 1 || s > 8) throw std::runtime_error("FCIdump: ORBSYM values must be between 1 and 8");
    orbital_offsets.push_back(orbital_numbers[s - 1].size());
    orbital_numbers[s - 1].push_back(++count);
    orbital_symmetries.push_back(s - 1);
  }
  orbital_block_dimensions.clear();
  orbital_block_dimensions.resize(8, 0);
  orbital_block_offsets.resize(8, 0);
  count = 0;
  for (auto i = 0; i < 8; i++) {
    orbital_block_offsets[i] = count;
    orbital_block_dimensions[i] = orbital_numbers[i].size();
    count += orbital_block_dimensions[i];
  }
  states.clear();
  states.push_back(I2aa);
  if (uhf) states.push_back(I2bb);
  if (uhf) states.push_back(I2ab);
  states.push_back(I1a);
  if (uhf) states.push_back(I1b);
  states.push_back(I0);
  currentState = states.begin();
}

static bool sameFile(const std::string& a, const std::string& b) {
  struct stat sa, sb;
  return stat(a.c_str(), &sa) == 0 && stat(b.c_str(), &sb) == 0 && sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
}

// create an empty, uniquely named file alongside target, with the same permissions; empty result on failure
static std::string temporaryFile(const std::string& target) {
  std::string name = target + ".XXXXXX";
  const int fd = mkstemp(&name[0]);
  if (fd < 0) return "";
  struct stat status;
  if (stat(target.c_str(), &status) == 0) fchmod(fd, status.st_mode & 07777);
  close(fd);
  return name;
}

bool molpro::FCIdump::write(std::string filename, fileType type, bool integrals) {
  if (filename.empty()) filename = _fileName;
  if (outputStream.is_open()) outputStream.close();
  outputStream.clear();
  rewind(); // before opening the output, so that an exception leaves it untouched

  // If the integrals are to be copied onto the file they come from, write to a temporary file
  // and rename it at the end, so that the source is not truncated before it has been read
  const bool inPlace = integrals && sameFile(filename, _fileName);
  std::string target = filename;
  std::string output = filename;
  if (inPlace) {
    char* resolved = realpath(filename.c_str(), nullptr); // replace the file, not a symbolic link to it
    if (resolved != nullptr) target = resolved;
    std::free(resolved);
    output = temporaryFile(target);
  }
  if (!output.empty()) outputStream.open(output.c_str());
  if (!outputStream.is_open()) {
    XOUT << "molpro::FCIdump::write failed to open " << filename << std::endl;
    if (inPlace && !output.empty()) std::remove(output.c_str());
    return false;
  }
  outputStream << "&FCI" << std::endl;
  size_t pos = 0;
  const auto masked = mask(namelistData);
  while ((pos = masked.find('=', pos)) != std::string::npos) {
    size_t pose = masked.find('=', pos + 1);
    pose = masked.find_last_of(',', pose) + 1;
    while (masked.substr(pose - 2, 1) == ",") pose--;
    pos = masked.find_last_of(',', pos) + 1;
    if (masked.substr(pos, pose - pos).find("DUMMY_KEY") == std::string::npos)
      outputStream << " " << namelistData.substr(pos, pose - pos) << std::endl;
    pos = pose;
  }
  outputStream << "/" << std::endl;
  outputStream << std::scientific << std::setprecision(16); // 17 significant digits, which is exact
  if (integrals) {
    int i, j, k, l;
    double value;
    while (nextIntegral(i, j, k, l, value) != endOfFile)
      writeIntegral(i, j, k, l, value);
  }
  if (inPlace) {
    outputStream.close();
    if (outputStream.fail() || std::rename(output.c_str(), target.c_str()) != 0) {
      XOUT << "molpro::FCIdump::write failed to replace " << filename << std::endl;
      std::remove(output.c_str());
      return false;
    }
    outputStream.open(target.c_str(), std::ios::app); // ready for further writeIntegral() calls
  }
  return outputStream.good();
}

void molpro::FCIdump::writeIntegral(int i, int j, int k, int l, double value) const {
  outputStream << value << " " << i << " " << j << " " << k << " " << l << std::endl;
}

molpro::FCIdump::integralType molpro::FCIdump::nextIntegral(int& i, int& j, int& k, int& l, double& value) const {
  if (states.empty()) rewind(); // not yet positioned
  integralType result = *currentState;
  if (stream >> value) {
    stream >> i;
    stream >> j;
    stream >> k;
    stream >> l;
  } else {
    stream.close();
    return endOfFile;
  }
  // following is tricky stuff reflecting historical structure of UHF and RHF FCIdump files
  if (i == 0) {
//    XOUT << "zero read uhf="<<uhf<<", *currentState="<<*currentState<<std::endl;
    if (uhf && *currentState != I0) {
      result = endOfRecord;
      currentState++;
//      XOUT << "end of Record signalled; *currentState="<<*currentState<<std::endl;
    } else {
//      XOUT << "real scalar signalled"<<std::endl;
      result = I0;
    }
  } else if (k == 0 && (*currentState != molpro::FCIdump::I1a && *currentState != molpro::FCIdump::I1b)) {
//    XOUT << "special state switch to "<<*(currentState+1)<<std::endl;
    result = (*currentState == molpro::FCIdump::I2aa) ? molpro::FCIdump::I1a : molpro::FCIdump::endOfRecord;
    ++currentState;
  }
//  XOUT << "molpro::FCIdump::nextIntegral i,j,k,l,value "<<i<<","<<j<<","<<k<<","<<l<<","<<value<<", result="<<result<<std::endl;
  return result;
}

molpro::FCIdump::integralType molpro::FCIdump::nextIntegral(unsigned int& symi,
                                                            size_t& i,
                                                            unsigned int& symj,
                                                            size_t& j,
                                                            unsigned int& symk,
                                                            size_t& k,
                                                            unsigned int& syml,
                                                            size_t& l,
                                                            double& value) const {
  int ii, jj, kk, ll;
  auto result = nextIntegral(ii, jj, kk, ll, value);
  if (result == molpro::FCIdump::endOfFile) return result;
//  std::cout << "nextIntegral "<<ii<<jj<<kk<<ll<<" "<<value<<std::endl;
  if (ii > 0) {
    symi = orbital_symmetries[ii - 1];
    i = orbital_offsets[ii - 1];
    symj = orbital_symmetries[jj - 1];
    j = orbital_offsets[jj - 1];
    if (kk > 0) {
      symk = orbital_symmetries[kk - 1];
      k = orbital_offsets[kk - 1];
      syml = orbital_symmetries[ll - 1];
      l = orbital_offsets[ll - 1];
    } else {
      symk = 8;
      syml = 8;
      k = l = 0;
    }
  } else {
    symi = 8;
    symj = 8;
    i = j = 0;
  }
//  std::cout << "symi="<<symi<<std::endl;
//  std::cout << "symk="<<symk<<std::endl;
//  std::cout << "result="<<result<<std::endl;
  return result;
}

static std::unique_ptr<molpro::FCIdump> dump;

void FCIdumpInitialise(const char* filename) {
//  printf("Initialise FCIDUMP from file %s\n",filename);
  dump.reset(); // close any previous file before opening the new one
  dump.reset(new molpro::FCIdump(std::string(filename)));
}

#include <cstring>
void FCIdumpParameterS(const char* key, char* value, int n) {
  const auto vals = dump->parameter(std::string(key), std::vector<std::string>());
  if (vals.empty() || n < 1) return;
  std::strncpy(value, vals[0].c_str(), n - 1);
  value[n - 1] = '\0';
}

void FCIdumpParameterI(const char* key, int* values, int n) {
  std::vector<int> vals(n);
  for (size_t i = 0; i < (size_t) n; i++) vals[i] = values[i];
  vals = dump->parameter(std::string(key), vals);
  for (size_t i = 0; i < vals.size() && i < (size_t) n; i++)
    values[i] = vals[i];
}

void FCIdumpParameterF(const char* key, double* values, int n) {
  std::vector<double> vals(n);
  for (size_t i = 0; i < (size_t) n; i++) vals[i] = values[i];
  vals = dump->parameter(std::string(key), vals);
  for (size_t i = 0; i < vals.size() && i < (size_t) n; i++)
    values[i] = vals[i];
}

void FCIdumpRewind() {
  dump->rewind();
}

int FCIdumpNextIntegral(int* i, int* j, int* k, int* l, double* valu) {
  int ii, jj, kk, ll;
  double vv;
  molpro::FCIdump::integralType type = dump->nextIntegral(ii, jj, kk, ll, vv);
  *i = ii;
  *j = jj;
  *k = kk;
  *l = ll;
  *valu = vv;
  return (int) type;
}

void FCIdumpAddParameterS(const char* key, const char* valu) {
  std::string keys(key);
  std::vector<std::string> valuess(1, valu);
  dump->addParameter(keys, valuess);
}

void FCIdumpAddParameterI(const char* key, const int values[], int n) {
  std::string keys(key);
  std::vector<int> valuess;
  for (size_t i = 0; i < (size_t) n; i++)
    valuess.push_back(values[i]);
  dump->addParameter(keys, valuess);
}

void FCIdumpAddParameterF(const char* key, const double values[], int n) {
  std::string keys(key);
  std::vector<double> valuess;
  for (size_t i = 0; i < (size_t) n; i++)
    valuess.push_back(values[i]);
  dump->addParameter(keys, valuess);
}

int FCIdumpWrite(const char* filename, int typc) {
  return dump->write(std::string(filename), (molpro::FCIdump::fileType) typc) ? 1 : 0;
}

void FCIdumpWriteIntegral(int i, int j, int k, int l, double valu) {
  dump->writeIntegral(i, j, k, l, valu);
}
