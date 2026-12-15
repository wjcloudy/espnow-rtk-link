package uk.rangepair.field;

// Immutable per-walk reference. Both the live readout and logged rows use this calculation.
final class MasterPoint {
    final double lat,lon,accuracy;
    static final String COLUMNS=",master_latitude,master_longitude,master_accuracy_m,distance_m";
    private MasterPoint(double lat,double lon,double accuracy){
        this.lat=lat;this.lon=lon;this.accuracy=accuracy;
    }
    static MasterPoint parse(String value){
        if(value==null)return null;
        String[] fields=value.split(",",-1);
        if(fields.length!=3)return null;
        try{
            double lat=Double.parseDouble(fields[0]),lon=Double.parseDouble(fields[1]);
            double acc=fields[2].isEmpty()?-1:Double.parseDouble(fields[2]);
            if(!(Math.abs(lat)<=85.0511287&&Math.abs(lon)<=180&&
                    (acc==-1||(acc>=0&&Double.isFinite(acc)))))return null;
            return new MasterPoint(lat,lon,acc);
        }catch(NumberFormatException ex){return null;}
    }
    String encode(){return lat+","+lon+","+(accuracy<0?"":Double.toString(accuracy));}
    double metres(double latitude,double longitude){
        double x=Math.sin(Math.toRadians(latitude-lat)*.5);
        double y=Math.sin(Math.toRadians(longitude-lon)*.5);
        double a=x*x+Math.cos(Math.toRadians(lat))*Math.cos(Math.toRadians(latitude))*y*y;
        return 12742017.6*Math.asin(Math.sqrt(Math.min(1,a)));
    }
    static String columns(MasterPoint p,boolean valid,double lat,double lon){
        if(p==null)return ",,,,";
        return ","+p.encode()+","+(valid?Double.toString(Math.round(p.metres(lat,lon)*10.0)/10.0):"");
    }
}
