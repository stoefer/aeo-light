//-----------------------------------------------------------------------------
// Unit test for the frame-position NCC matcher and the portable mover.
// Build: g++ -std=c++17 -I.. framepositionqc_test.cpp ../framepositionqc.cpp
//-----------------------------------------------------------------------------

#include "framepositionqc.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

static int g_failures = 0;

static void Expect(bool cond, const std::string &message)
{
	if(cond) return;
	std::cerr << "FAIL: " << message << "\n";
	++g_failures;
}

static double RowSignal(int row)
{
	unsigned int x = (unsigned int)(row + 17);
	x = x * 1664525u + 1013904223u;
	const double u = (double)((x >> 8) & 0xffffff) / (double)0xffffff;
	return 0.05 + 0.90 * u;
}

static std::vector<double> MakeProfile(int height)
{
	std::vector<double> profile(height);
	for(int i = 0; i < height; ++i)
		profile[i] = RowSignal(i);
	return profile;
}

// Positive rowsDown moves the feature down (higher row index).
static std::vector<double> ShiftDown(const std::vector<double> &src, int rowsDown)
{
	std::vector<double> dst(src.size(), 0.5);
	for(int i = 0; i < (int)src.size(); ++i)
	{
		const int from = i - rowsDown;
		if(from >= 0 && from < (int)src.size())
			dst[i] = src[from];
	}
	return dst;
}

static void RemoveTree(const std::string &path)
{
	if(path.find("/tmp/aeo-frameposition-") != 0) return;
	const std::string cmd = "rm -rf -- " + path;
	if(std::system(cmd.c_str()) != 0)
		std::cerr << "cleanup failed for " << path << "\n";
}

static bool WriteBytes(const std::string &path, const std::string &body)
{
	std::ofstream out(path.c_str(), std::ios::binary);
	if(!out) return false;
	out << body;
	return out.good();
}

static bool FileExists(const std::string &path)
{
	struct stat st;
	return stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

static void TestMatcher()
{
	const int height = 400;
	const int row = 200;
	const int tolerance = 8;
	const int search = 80;
	const std::vector<double> reference = MakeProfile(height);

	Expect(TemplateHalfHeight(height) == 20, "half-height of 400 is 20");
	Expect(TemplateHalfHeight(100) == 12, "half-height floors at 12");
	Expect(TemplateHalfHeight(2000) == 48, "half-height caps at 48");
	Expect(ReferenceRowFromNormalizedTop(1000, 0.0) == 0, "top row is 0");
	Expect(ReferenceRowFromNormalizedTop(1000, 1.0) == 999, "bottom row");
	Expect(DefaultSearchRadius(kDefaultPositionTolerancePx) == 120,
			"default search radius");
	Expect(DefaultSearchRadius(50) == 150, "search grows with tolerance");
	Expect(ClampSearchRadius(4, 8) == 8, "search radius is at least tolerance");

	const FramePositionMatch identical = MatchRowProfiles(
			reference, reference, row, tolerance, search);
	Expect(identical.readable, "identical profile is readable");
	Expect(identical.matched, "identical profile matches");
	Expect(identical.deviationPixels == 0, "identical deviation is 0");
	Expect(identical.correlation > 0.99, "identical correlation is ~1");
	Expect(!identical.outsideTolerance, "identical is inside tolerance");
	Expect(!ShouldMoveFrame(identical), "identical frame is kept");

	const std::vector<double> down20 = ShiftDown(reference, 20);
	const FramePositionMatch shifted20 = MatchRowProfiles(
			reference, down20, row, tolerance, search);
	Expect(shifted20.matched, "20px shift still correlates");
	Expect(shifted20.correlation > 0.9, "20px correlation stays high");
	Expect(shifted20.deviationPixels == 20,
			"positive deviation means the feature moved down");
	Expect(shifted20.outsideTolerance, "20px is outside tolerance 8");
	Expect(ShouldMoveFrame(shifted20), "20px shift is moved");

	const std::vector<double> down3 = ShiftDown(reference, 3);
	const FramePositionMatch shifted3 = MatchRowProfiles(
			reference, down3, row, tolerance, search);
	Expect(shifted3.matched, "3px shift matches");
	Expect(shifted3.deviationPixels == 3, "3px deviation");
	Expect(!shifted3.outsideTolerance, "3px is inside tolerance 8");
	Expect(!ShouldMoveFrame(shifted3), "3px shift is kept");

	const std::vector<double> flat(height, 0.4);
	const FramePositionMatch flatCandidate = MatchRowProfiles(
			reference, flat, row, tolerance, search);
	Expect(flatCandidate.readable, "flat candidate profile is readable data");
	Expect(!flatCandidate.matched, "flat candidate is not a successful match");
	Expect(flatCandidate.correlation < kFramePositionMinCorrelation,
			"flat correlation stays below the match threshold");
	Expect(flatCandidate.outsideTolerance, "flat candidate is outside tolerance");
	Expect(ShouldMoveFrame(flatCandidate), "low correlation is moved");

	const FramePositionMatch flatReference = MatchRowProfiles(
			flat, flat, row, tolerance, search);
	Expect(!flatReference.matched, "flat reference is not a successful match");
	Expect(!flatReference.outsideTolerance,
			"flat reference does not mark frames outside tolerance");
	Expect(!ShouldMoveFrame(flatReference), "flat reference does not move");

	const std::vector<double> empty;
	const FramePositionMatch unreadable = MatchRowProfiles(
			reference, empty, row, tolerance, search);
	Expect(!unreadable.readable, "empty profile is unreadable");
	Expect(!unreadable.matched, "unreadable profile is not a successful match");
	Expect(!unreadable.outsideTolerance, "unreadable profile is not outside");
	Expect(!ShouldMoveFrame(unreadable), "unreadable frame is not moved");

	int moved = 0;
	int kept = 0;
	int unreadableCount = 0;
	const std::vector<double> samples[5] = {
		reference, down3, down20, flat, empty
	};
	const int found = 4;
	for(int i = 0; i < 5; ++i)
	{
		if(samples[i].empty())
		{
			++unreadableCount;
			continue;
		}
		const FramePositionMatch match = MatchRowProfiles(
				reference, samples[i], row, tolerance, search);
		if(!match.readable) ++unreadableCount;
		else if(ShouldMoveFrame(match)) ++moved;
		else ++kept;
	}
	Expect(found == 4, "starting set counts readable synthetic frames");
	Expect(moved == 2, "moved count is the 20px shift and the flat frame");
	Expect(kept == 2, "kept count is identical and the 3px shift");
	Expect(unreadableCount == 1, "empty profile is unreadable");
	std::cout << "synthetic counts: gevonden=" << found
			<< " verplaatst=" << moved
			<< " behouden=" << kept
			<< " onleesbaar=" << unreadableCount << "\n";
}

static void TestMover()
{
	char tmpl[] = "/tmp/aeo-frameposition-XXXXXX";
	char *made = mkdtemp(tmpl);
	Expect(made != NULL, "temp directory created");
	if(!made) return;
	const std::string root(made);

	const std::string reel = root + "/reel";
	const std::string other = root + "/other";
	const std::string dest = root + "/fout-gepositioneerd";
	Expect(mkdir(reel.c_str(), 0755) == 0, "source dir");
	Expect(mkdir(other.c_str(), 0755) == 0, "second source dir");
	Expect(WriteBytes(reel + "/frame.jpg", "frame-a"), "write frame a");
	Expect(WriteBytes(reel + "/keep.jpg", "stay"), "write sentinel");
	Expect(WriteBytes(other + "/frame.jpg", "frame-b"), "write frame b");

	const PortableMoveResult first =
			MoveFrameFilePortable(reel + "/frame.jpg", dest);
	Expect(first.moved, "first frame moved");
	Expect(first.destinationPath == dest + "/frame.jpg", "first dest name");
	Expect(!FileExists(reel + "/frame.jpg"), "source file left the reel");
	Expect(FileExists(dest + "/frame.jpg"), "dest file exists");
	Expect(FileExists(reel + "/keep.jpg"), "sentinel stayed in the source dir");

	struct stat dirStat;
	Expect(stat(reel.c_str(), &dirStat) == 0 && S_ISDIR(dirStat.st_mode),
			"source folder was not deleted");

	const PortableMoveResult second =
			MoveFrameFilePortable(other + "/frame.jpg", dest);
	Expect(second.moved, "colliding name still moves");
	Expect(second.destinationPath == dest + "/frame_1.jpg",
			"numeric suffix avoids overwrite");
	Expect(FileExists(dest + "/frame.jpg"), "original dest kept");
	Expect(FileExists(dest + "/frame_1.jpg"), "suffixed dest exists");

	const PortableMoveResult refused =
			MoveFrameFilePortable(dest + "/frame.jpg", dest);
	Expect(!refused.moved, "same directory is not a move");
	Expect(refused.failed, "same directory fails");
	Expect(FileExists(dest + "/frame.jpg"), "file stayed when dest is source");

	const std::string missing = UniqueDestinationPath(
			dest, "frame.jpg",
			[](const std::string &path) { return FileExists(path); });
	Expect(missing == dest + "/frame_2.jpg", "next free suffix is _2");

	RemoveTree(root);
	struct stat gone;
	Expect(stat(root.c_str(), &gone) != 0, "temp tree removed");
}

int main()
{
	TestMatcher();
	TestMover();
	if(g_failures)
	{
		std::cerr << g_failures << " failure(s)\n";
		return 1;
	}
	std::cout << "framepositionqc tests passed\n";
	return 0;
}
