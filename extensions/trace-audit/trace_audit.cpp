// Offline synthetic trace analysis only: does not connect to ROS, motors or a wheelchair.
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

struct Point { double time, x, y; };
struct Summary { std::size_t samples=0, segments=0, stationary=0; double duration=0, distance=0, peak=0; };
double numeric(std::string_view s) {
    if (s.empty()) throw std::runtime_error("empty numeric field");
    double value{};
    auto [ptr,ec]=std::from_chars(s.data(),s.data()+s.size(),value);
    if (ec != std::errc{} || ptr != s.data()+s.size() || !std::isfinite(value) || std::fabs(value)>1e6)
        throw std::runtime_error("invalid or out-of-range number");
    return value;
}
Point parse(std::string_view line) {
    std::array<double,3> result{};
    for(std::size_t i=0;i<3;++i){
        auto comma=line.find(',');
        if((i<2 && comma==std::string_view::npos)||(i==2 && comma!=std::string_view::npos))
            throw std::runtime_error("expected exactly three CSV fields");
        result[i]=numeric(line.substr(0,comma));
        if(i<2)line.remove_prefix(comma+1);
    }
    if(result[0]<0)throw std::runtime_error("timestamp must be nonnegative");
    return {result[0],result[1],result[2]};
}
std::vector<Point> read_points(std::istream& stream) {
    std::string line;
    if(!std::getline(stream,line)||line!="time_s,x_m,y_m")throw std::runtime_error("unexpected CSV header");
    std::vector<Point> points;
    while(std::getline(stream,line)){
        if(line.size()>256||points.size()>=10000)throw std::runtime_error("trace bounds exceeded");
        Point p=parse(line);
        if(!points.empty() && p.time<=points.back().time)throw std::runtime_error("timestamps must strictly increase");
        points.push_back(p);
    }
    if(stream.bad()||points.size()<2)throw std::runtime_error("trace requires at least two valid samples");
    return points;
}
Summary analyze(const std::vector<Point>& points) {
    Summary s;s.samples=points.size();s.segments=points.size()-1;s.duration=points.back().time-points.front().time;
    for(std::size_t i=1;i<points.size();++i){
        const auto& a=points[i-1];const auto& b=points[i];
        const double length=std::hypot(b.x-a.x,b.y-a.y);
        const double speed=length/(b.time-a.time);
        if(!std::isfinite(speed))throw std::runtime_error("nonfinite segment speed");
        s.distance+=length;s.peak=std::max(s.peak,speed);if(length==0)++s.stationary;
    }
    return s;
}
int main(int argc,char** argv) {
    try{
        if(argc!=2)throw std::runtime_error("usage: trace-audit TRACE.csv");
        std::ifstream file(argv[1]);if(!file)throw std::runtime_error("cannot open trace");
        file.seekg(0,std::ios::end);const auto size=file.tellg();if(size<0||size>3000000)throw std::runtime_error("trace file too large");file.seekg(0);
        const auto s=analyze(read_points(file));
        std::cout<<std::setprecision(12)<<"{\n  \"samples\": "<<s.samples<<",\n  \"segments\": "<<s.segments
                 <<",\n  \"stationary_segments\": "<<s.stationary<<",\n  \"elapsed_s\": "<<s.duration
                 <<",\n  \"path_length_m\": "<<s.distance<<",\n  \"peak_segment_speed_m_s\": "<<s.peak
                 <<",\n  \"mean_speed_m_s\": "<<s.distance/s.duration<<"\n}\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<"Trace error: "<<e.what()<<'\n';return 2;}
}
