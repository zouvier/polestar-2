#pragma once

#include "project_cli.hpp"
#include "p2/clearance.hpp"
#include <cstdlib>
#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

namespace p2::project {
inline Json openings(const fs::path& bundle,const fs::path& out){
    auto dir=fs::canonical(bundle)/"references"/"openings";
    std::vector<std::string> files{"index.json"};
    auto report=readJson(dir/"index.json");
    auto& entries=report.at("openings");
    if(report.at("units")!="mm"||report.at("fit_verified")!=false||
       !report.contains("model_bounds_mm")||entries.size()!=6)
        throw std::invalid_argument("Expected the installed project opening study");
    for(std::string id:{"front-door-l","front-door-r","rear-door-l","rear-door-r","liftback","hood"}){
        files.push_back(id+".dxf");
        if(entries.at(id).at("file")!=files.back())throw std::invalid_argument("Wrong opening file for "+id);
    }
    for(auto& file:files)
        if(fs::canonical(dir/file)!=dir/file||!fs::is_regular_file(dir/file))
            throw std::invalid_argument("Missing installed opening file "+file);
    fs::create_directories(out);
    for(auto& file:files)fs::copy_file(dir/file,out/file);
    return report;
}

// Use the source tree that built p2. Neither the working directory nor
// a supplied bundle may provide an export script. No shell parses paths.
inline int runWriter(const fs::path& bundle,const fs::path& out,const Json& job){
    auto script=fs::path(__FILE__).parent_path()/"project_cli.py";
    if(!script.is_absolute()||!fs::is_regular_file(script))
        throw std::runtime_error("Rebuild p2 from the project source tree containing tools/project_cli.py");
    auto env=script.parent_path().parent_path()/".venv";
    auto configured=std::getenv("PYTHON");
#ifdef _WIN32
    auto python=env/"Scripts"/"python.exe";
    if(configured&&*configured)python=configured;
    else if(!fs::exists(python))python="python";
    auto quote=[](const fs::path& p){return L"\""+p.wstring()+L"\"";};
    auto payload=job.dump();
    std::wstring escaped=L"\"";
    for(char c:payload){if(c=='"')escaped+=L'\\';escaped+=c;}
    escaped+=L'"';
    auto code=_wspawnlp(_P_WAIT,python.c_str(),quote(python).c_str(),L"-I",L"-B",
                        quote(script).c_str(),quote(bundle).c_str(),quote(out).c_str(),escaped.c_str(),nullptr);
    if(code>=0)return int(code);
#else
    auto python=env/"bin"/"python";
    if(configured&&*configured)python=configured;
    else if(!fs::exists(python))python="python3";
    execlp(python.c_str(),python.c_str(),"-I","-B",script.c_str(),bundle.c_str(),out.c_str(),
           job.dump().c_str(),static_cast<char*>(nullptr));
#endif
    throw std::runtime_error("Cannot start the project Python interpreter. Set PYTHON to its executable");
}

inline int exportFile(const fs::path& bundle,const fs::path& out,const std::string& id,
                      bool assembly,double scale,const links::Settings& settings){
    auto ext=out.extension();
    if(ext!=".3mf"&&ext!=".stl"&&ext!=".glb")throw std::invalid_argument("Choose .3mf, .stl or .glb");
    if(ext==".glb"&&scale!=1.)throw std::invalid_argument("GLB inspection assets always use the full model scale");
    if(fs::exists(fs::symlink_status(out)))throw std::invalid_argument("Choose a new output file");
    auto selection=clearance::bundleSelection(bundle,id,assembly);
    if(ext==".stl"){
        if(selection.members.size()!=1)throw std::invalid_argument("Use .3mf or .glb for multiple pieces");
        auto& piece=selection.members.begin()->second;
        if(out.has_parent_path())fs::create_directories(out.parent_path());
        if(scale==1.)fs::copy_file(bundle/piece.identity.at("stl").get<std::string>(),out);
        else writeStl(out,piece.solid(),scale);
        return 0;
    }

    Json job={{"id",id},{"assembly",assembly},{"scale",scale},{"count",selection.members.size()}};
    if(!settings.empty()){
        // One quaternion and translation per distinct registration. Indices
        // refer to the full ordered catalogue, including its shared rows.
        auto doc=readJson(bundle/"reports"/"parts.json");
        std::map<FrameKey,size_t> groups;
        Json transforms=Json::array();
        size_t index=0,moved=0;
        for(auto& row:doc.at("components")){
            size_t current=index++;
            if(!row.at("individual_stl").get<bool>())continue;
            Frame frame{row.at("motion_track").get<std::string>()};
            if(frame.track.empty())continue;
            frame.install(row);
            auto t=frame.pose(settings);
            if(length(t.q)==0.&&length(t.shift)==0.)continue;
            auto [it,fresh]=groups.try_emplace(frame.key(),groups.size());
            if(fresh)transforms.push_back(t.json());
            transforms[it->second]["rows"].push_back(current);
            ++moved;
        }
        Model empty;
        job["report"]=links::pose(empty,settings);
        job["report"]["moving_components"]=moved;
        job["transforms"]=std::move(transforms);
    }
    return runWriter(fs::canonical(bundle),fs::absolute(out),job);
}
} // namespace p2::project
