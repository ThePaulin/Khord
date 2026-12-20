// Global alignment of nonempty sixteenth-note attack bins by pitch class.
// Input is two sequences of chroma masks. Output is matched index pairs.
#include <algorithm>
#include <iostream>
#include <vector>

std::vector<int> readMasks()
{
    int n;
    std::cin >> n;
    std::vector<int> masks(n);
    for (auto& mask : masks) std::cin >> mask;
    return masks;
}

int main()
{
    const auto x = readMasks(), y = readMasks();
    const size_t width = y.size() + 1;
    std::vector<unsigned char> path((x.size() + 1) * width);
    std::vector<int> row(width);
    for (size_t j = 1; j < width; ++j) row[j] = row[j - 1] - 3;
    for (size_t i = 1; i <= x.size(); ++i)
    {
        int diagonal = row[0];
        row[0] -= 3;
        for (size_t j = 1; j < width; ++j)
        {
            const int a = x[i-1], b = y[j-1];
            const int score = diagonal + 12 * __builtin_popcount(a & b)
                              / __builtin_popcount(a | b) - 5;
            diagonal = row[j];
            row[j] = std::max({score, diagonal - 3, row[j-1] - 3});
            path[i * width + j] = row[j] == score ? 3 : row[j] == diagonal - 3 ? 1 : 2;
        }
    }
    for (size_t i = x.size(), j = y.size(); i && j;)
    {
        auto step = path[i * width + j];
        if (step & 1) --i;
        if (step & 2) --j;
        if (step == 3 && (x[i] & y[j])) std::cout << i << ' ' << j << '\n';
    }
}
